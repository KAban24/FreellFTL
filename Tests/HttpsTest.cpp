#include "../protocol/https.hpp"
#include "TlsTestPems.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

using namespace ftl;
using namespace ftl::protocol;
using namespace ftl::http;

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* expression, int line) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, line,
                     expression);
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

bool contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

struct testContext {
    int calls = 0;
};

struct downgradeContext {
    std::string target;
    std::atomic<int> hits{0};
};

void downgradeLeakHandler(httpRequest&, httpResponse& response,
                          void* context) noexcept {
    auto* info = static_cast<downgradeContext*>(context);
    if (info != nullptr) {
        info->hits.fetch_add(1, std::memory_order_relaxed);
    }
    response.text("leaked");
}

void downgradeRedirectHandler(httpRequest&, httpResponse& response,
                              void* context) noexcept {
    auto* info = static_cast<downgradeContext*>(context);
    if (info != nullptr) {
        response.redirect(httpStatus::found, info->target.c_str());
    }
}

void helloHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.status(200);
    (void)response.header("Content-Type", "text/plain");
    response.text("hello-https");
}

void echoHandler(httpRequest& request, httpResponse& response,
                 void*) noexcept {
    response.status(200);
    const ftl::net::ByteSpan body = request.body();
    if (body.Length != 0) {
        response.text(reinterpret_cast<const char*>(body.Data), body.Length);
    } else {
        response.text("");
    }
}

void putHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("put-ok");
}

void patchHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("patch-ok");
}

void delHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("del-ok");
}

void headHandler(httpRequest&, httpResponse& response, void*) noexcept {
    (void)response.header("X-Head", "yes");
    response.text("head-body");
}

void optionsHandler(httpRequest&, httpResponse& response, void*) noexcept {
    (void)response.header("Allow", "GET, OPTIONS");
    response.status(204);
}

void apiInfoHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("api-info");
}

void contextHandler(httpRequest&, httpResponse& response,
                    void* context) noexcept {
    testContext* ctx = static_cast<testContext*>(context);
    if (ctx != nullptr) {
        ++ctx->calls;
    }
    response.text("ctx-ok");
}

void mwHandler(httpRequest&, httpResponse& response, void*,
               httpNext& next) noexcept {
    (void)response.header("X-Mw", "1");
    next.next();
}

void mwRoute(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("mw-ok");
}

void notFoundHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("custom-404");
}

void methodNotAllowedHandler(httpRequest&, httpResponse& response,
                             void*) noexcept {
    response.text("custom-405");
}

void errorHandlerFn(httpRequest&, httpResponse& response, void*) noexcept {
    response.status(500);
    response.text("custom-500");
}

void failHandler(httpRequest&, httpResponse& response, void*) noexcept {
    (void)response.header("Bad Name", "x");
    response.text("never");
}

bool writeFile(const std::string& path, const char* content) {
    FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const std::size_t length = std::strlen(content);
    const std::size_t written = std::fwrite(content, 1, length, file);
    std::fclose(file);
    return written == length;
}

std::string runCommand(const std::string& command, int* exitStatus) {
    std::string output;
    FILE* pipe = ::popen(command.c_str(), "r");
    if (pipe == nullptr) {
        if (exitStatus != nullptr) {
            *exitStatus = -1;
        }
        return output;
    }
    char buffer[1024];
    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
    }
    const int status = ::pclose(pipe);
    if (exitStatus != nullptr) {
        *exitStatus = status;
    }
    return output;
}

void startServerRoutes(httpsServer& server, testContext* ctx,
                       const char* staticDir) {
    server.get("/hello", helloHandler)
        .post("/echo", echoHandler)
        .put("/put", putHandler)
        .patch("/patch", patchHandler)
        .del("/del", delHandler)
        .head("/head", headHandler)
        .options("/options", optionsHandler);
    server.route("/ctx").get(contextHandler, ctx);
    server.get("/mw", mwRoute);
    server.group("/api").get("/info", apiInfoHandler);
    server.use(mwHandler);
    server.notFound(notFoundHandler);
    server.methodNotAllowed(methodNotAllowedHandler);
    server.errorHandler(errorHandlerFn);
    server.get("/fail", failHandler);
    if (staticDir != nullptr) {
        server.staticDir("/static", staticDir);
    }
}

void testHttpsServerAndClient() {
    const std::string dir =
        "/tmp/ftl_https_test_" + std::to_string(static_cast<long>(getpid()));
    (void)::mkdir(dir.c_str(), 0700);
    const std::string staticFile = dir + "/hello.txt";
    CHECK(writeFile(staticFile, "static-file"));
    const std::string caPath = dir + "/ca.pem";
    const std::string certPath = dir + "/server.pem";
    const std::string keyPath = dir + "/server.key";
    CHECK(writeFile(caPath, caCertPem));
    CHECK(writeFile(certPath, serverCertPem));
    CHECK(writeFile(keyPath, serverKeyPem));

    testContext ctx;
    httpsServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(2)
        .backlog(128)
        .maxConnections(64)
        .timeouts(5000, 5000, 5000, 5000)
        .keepAlive(true)
        .maxHeader(8192)
        .maxBody(65536)
        .cert(serverCertPem)
        .key(serverKeyPem)
        .alpn("http/1.1")
        .verifyClient(false)
        .context(&ctx);
    startServerRoutes(server, &ctx, dir.c_str());
    CHECK(server.start());
    CHECK(server.running());
    CHECK(server.port() != 0);
    CHECK(server.workerCount() == 2u);
    CHECK(server.context() == &ctx);
    const u16 port = server.port();

    const std::string base =
        "https://localhost:" + std::to_string(static_cast<unsigned>(port));

    httpsClient client;
    client.set.caPem(caCertPem);
    client.set.verifyHost(true);
    {
        const std::string url = base + "/hello";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.status == 200u);
        CHECK(response.body() == "hello-https");
        CHECK(client.connected());
    }
    {
        const std::string url = base + "/echo";
        const httpClientResponse response =
            client.post(url.c_str(), "post-body");
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.status == 200u);
        CHECK(response.body() == "post-body");
        CHECK(client.connected());
    }
    {
        const std::string url = base + "/put";
        CHECK(client.put(url.c_str(), "p").body() == "put-ok");
        const std::string patchUrl = base + "/patch";
        CHECK(client.patch(patchUrl.c_str(), "q").body() == "patch-ok");
        const std::string delUrl = base + "/del";
        CHECK(client.del(delUrl.c_str()).body() == "del-ok");
        const std::string headUrl = base + "/head";
        const httpClientResponse head = client.head(headUrl.c_str());
        CHECK(head.status == 200u);
        CHECK(head.body().empty());
        const ftl::string* headValue = head.header("X-Head");
        CHECK(headValue != nullptr && *headValue == "yes");
        const std::string optionsUrl = base + "/options";
        httpClientRequest optionsRequest("OPTIONS");
        optionsRequest.setUrl(optionsUrl.c_str());
        const httpClientResponse options = client.send(optionsRequest);
        CHECK(options.status == 204u);
        const ftl::string* allow = options.header("Allow");
        CHECK(allow != nullptr && *allow == "GET, OPTIONS");
    }
    {
        const std::string url = base + "/api/info";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.body() == "api-info");
    }
    {
        const std::string url = base + "/ctx";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.body() == "ctx-ok");
        CHECK(ctx.calls == 1);
    }
    {
        const std::string url = base + "/mw";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        const ftl::string* header = response.header("X-Mw");
        CHECK(header != nullptr && *header == "1");
    }
    {
        const std::string url = base + "/static/hello.txt";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.status == 200u);
        CHECK(response.body() == "static-file");
    }
    {
        const std::string url = base + "/missing";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.status == 404u);
        CHECK(response.body() == "custom-404");
    }
    {
        const std::string url = base + "/hello";
        const httpClientResponse response = client.post(url.c_str(), "x");
        CHECK(response.status == 405u);
        CHECK(response.body() == "custom-405");
    }
    {
        const std::string url = base + "/fail";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.status == 500u);
        CHECK(response.body() == "custom-500");
    }
    {
        httpsClient insecure;
        insecure.set.verifyPeer(false);
        const std::string url = base + "/hello";
        const httpClientResponse response = insecure.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.body() == "hello-https");
    }
    {
        httpsClient wrongCa;
        wrongCa.set.caPem(rogueCaCertPem);
        const std::string url = base + "/hello";
        const httpClientResponse response = wrongCa.get(url.c_str());
        CHECK(response.error != httpClientStatus::ok);
    }
    {
        httpsClient wrongHost;
        wrongHost.set.caPem(caCertPem);
        const std::string url =
            "https://127.0.0.2:" + std::to_string(static_cast<unsigned>(port)) +
            "/hello";
        const httpClientResponse response = wrongHost.get(url.c_str());
        CHECK(response.error != httpClientStatus::ok);
    }

    const httpStats stats = server.stats();
    CHECK(stats.requests >= 14u);
    CHECK(stats.responses >= 10u);
    CHECK(stats.bytesSent > 0u);
    CHECK(stats.notFound >= 1u);
    CHECK(stats.methodNotAllowed >= 1u);
    CHECK(stats.errors >= 1u);

    if (std::system("command -v curl >/dev/null 2>&1") == 0) {
        int exitStatus = -1;
        std::string command =
            "curl -sS --cacert " + caPath + " " + base + "/hello";
        std::string output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "hello-https"));
        command = "curl -sS --cacert " + caPath + " -X POST -d 'curl-body' " +
                  base + "/echo";
        output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "curl-body"));
        command = "curl -sS --cacert " + caPath + " " + base +
                  "/static/hello.txt";
        output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "static-file"));
        command = "curl -sS --cacert " + caPath + " " + base + "/hello " +
                  base + "/api/info";
        output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "hello-https"));
        CHECK(contains(output, "api-info"));
        command = "curl -sS --cacert " + caPath + " -w '\\n%{http_code}' " +
                  base + "/missing";
        output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "custom-404"));
        CHECK(contains(output, "404"));
        command = "curl -sS --cacert " + caPath + " -o /dev/null -w '%{http_code}' " +
                  base + "/hello";
        output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(output == "200");
    }
    server.stop();

    downgradeContext downgrade;
    ftl::http::httpServer leakServer;
    leakServer.set.host("127.0.0.1").port(0).workers(1);
    leakServer.get("/leak", downgradeLeakHandler, &downgrade);
    CHECK(leakServer.start());
    CHECK(leakServer.port() != 0);
    downgrade.target = "http://127.0.0.1:" +
                       std::to_string(static_cast<unsigned>(leakServer.port())) +
                       "/leak";

    testContext selfCtx;
    httpsServer selfServer;
    selfServer.set
        .bind("127.0.0.1", 0)
        .workers(1)
        .cert(selfSignedCertPem)
        .key(serverKeyPem)
        .alpn("http/1.1")
        .context(&selfCtx);
    selfServer.get("/hello", helloHandler);
    selfServer.get("/downgrade", downgradeRedirectHandler, &downgrade);
    CHECK(selfServer.start());
    const u16 selfPort = selfServer.port();
    const std::string selfBase = "https://localhost:" +
                                 std::to_string(static_cast<unsigned>(selfPort));
    {
        httpsClient insecure;
        insecure.set.verifyPeer(false);
        const std::string url = selfBase + "/hello";
        const httpClientResponse response = insecure.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.body() == "hello-https");
    }
    {
        httpsClient insecure;
        insecure.set.verifyPeer(false);
        httpClientRequest request("GET");
        const std::string url = selfBase + "/downgrade";
        request.setUrl(url.c_str());
        request.header("Authorization", "Bearer secret");
        request.header("Cookie", "sid=secret");
        const httpClientResponse response = insecure.send(request);
        CHECK(response.error == httpClientStatus::insecureRedirect);
        CHECK(response.error != httpClientStatus::ok);
        CHECK(downgrade.hits.load() == 0);
    }
    {
        httpsClient bad;
        bad.set.caPem(caCertPem);
        const std::string url = selfBase + "/hello";
        const httpClientResponse response = bad.get(url.c_str());
        CHECK(response.error != httpClientStatus::ok);
    }
    if (std::system("command -v curl >/dev/null 2>&1") == 0) {
        int exitStatus = -1;
        const std::string command =
            "curl -sS -k " + selfBase + "/hello";
        const std::string output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "hello-https"));
    }
    selfServer.stop();
    leakServer.stop();

    (void)::unlink(staticFile.c_str());
    (void)::unlink(caPath.c_str());
    (void)::unlink(certPath.c_str());
    (void)::unlink(keyPath.c_str());
    (void)::rmdir(dir.c_str());
}

} // namespace

int main() {
    testHttpsServerAndClient();
    std::printf("HttpsTest: checks=%d failures=%d\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
