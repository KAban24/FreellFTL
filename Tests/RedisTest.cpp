#include "protocol/redis.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

using namespace ftl;
using namespace ftl::protocol;

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "REDIS CHECK failed: %s\n", message);
    }
}

ftl::string toFtl(const std::string& value) {
    return ftl::string(value.data(), value.size());
}

std::string toStd(const ftl::string& value) {
    return std::string(value.data(), value.size());
}

redisStatus decodeBytes(const std::string& bytes, redisValue* out,
                        usize* consumed = nullptr,
                        const redisLimits& limits = redisLimits{}) {
    return redisDecodeValue(
        reinterpret_cast<const u8*>(bytes.data()), bytes.size(), out,
        consumed, limits);
}

std::string encodeValue(const redisValue& value) {
    ftl::string wire;
    const redisStatus status = redisEncodeValue(&wire, value);
    check(status == redisStatus::ok, "encodeValue ok");
    return toStd(wire);
}

bool sameValue(const redisValue& left, const redisValue& right) {
    if (left.type != right.type || left.number != right.number ||
        left.real != right.real || left.text != right.text ||
        left.format != right.format ||
        left.elements.size() != right.elements.size()) {
        return false;
    }
    for (usize i = 0; i < left.elements.size(); ++i) {
        if (!sameValue(left.elements[i], right.elements[i])) {
            return false;
        }
    }
    return true;
}

bool sendAllFd(int fd, const std::string& data) {
    size_t total = 0;
    while (total < data.size()) {
        const ssize_t sent = ::send(fd, data.data() + total,
                                    data.size() - total, MSG_NOSIGNAL);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (sent == 0) {
            return false;
        }
        total += static_cast<size_t>(sent);
    }
    return true;
}

std::string respBulk(const std::string& value) {
    return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
}

std::string respSimple(const std::string& value) {
    return "+" + value + "\r\n";
}

std::string respError(const std::string& value) {
    return "-" + value + "\r\n";
}

std::string respInt(long long value) {
    return ":" + std::to_string(value) + "\r\n";
}

std::string respArray(const std::vector<std::string>& items) {
    std::string out = "*" + std::to_string(items.size()) + "\r\n";
    for (size_t i = 0; i < items.size(); ++i) {
        out += items[i];
    }
    return out;
}

std::string upperAscii(std::string value) {
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] >= 'a' && value[i] <= 'z') {
            value[i] = static_cast<char>(value[i] - 'a' + 'A');
        }
    }
    return value;
}

bool parseSigned(const std::string& text, long long* out) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno != 0 || end == nullptr || *end != '\0') {
        return false;
    }
    *out = value;
    return true;
}

bool tryParseCommand(const std::string& pending,
                     std::vector<std::string>& args, size_t* consumed,
                     bool* malformed) {
    args.clear();
    *malformed = false;
    if (pending.size() < 2) {
        return false;
    }
    if (pending[0] != '*') {
        *malformed = true;
        return false;
    }
    const size_t firstCrlf = pending.find("\r\n");
    if (firstCrlf == std::string::npos) {
        return false;
    }
    long long count = 0;
    if (!parseSigned(pending.substr(1, firstCrlf - 1), &count) ||
        count < 0 || count > 1024) {
        *malformed = true;
        return false;
    }
    size_t pos = firstCrlf + 2;
    for (long long i = 0; i < count; ++i) {
        if (pos >= pending.size()) {
            return false;
        }
        if (pending[pos] != '$') {
            *malformed = true;
            return false;
        }
        const size_t headerCrlf = pending.find("\r\n", pos);
        if (headerCrlf == std::string::npos) {
            return false;
        }
        long long length = 0;
        if (!parseSigned(pending.substr(pos + 1, headerCrlf - pos - 1),
                         &length) || length < 0) {
            *malformed = true;
            return false;
        }
        const size_t body = headerCrlf + 2;
        const size_t need = static_cast<size_t>(length);
        if (pending.size() < body + need + 2) {
            return false;
        }
        if (pending[body + need] != '\r' ||
            pending[body + need + 1] != '\n') {
            *malformed = true;
            return false;
        }
        args.push_back(pending.substr(body, need));
        pos = body + need + 2;
    }
    *consumed = pos;
    return true;
}

class respTestServer {
public:
    respTestServer() {
        listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        int reuse = 1;
        (void)::setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &reuse,
                           static_cast<socklen_t>(sizeof(reuse)));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(0);
        (void)::bind(listenFd_, reinterpret_cast<sockaddr*>(&address),
                     static_cast<socklen_t>(sizeof(address)));
        (void)::listen(listenFd_, 16);
        socklen_t length = static_cast<socklen_t>(sizeof(address));
        (void)::getsockname(listenFd_, reinterpret_cast<sockaddr*>(&address),
                            &length);
        port_ = ntohs(address.sin_port);
        thread_ = std::thread([this]() { run(); });
    }

    ~respTestServer() {
        stop_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        if (listenFd_ >= 0) {
            (void)::close(listenFd_);
        }
    }

    respTestServer(const respTestServer&) = delete;
    respTestServer& operator=(const respTestServer&) = delete;

    uint16_t port() const { return port_; }
    int authCount() const { return authCount_.load(); }
    int selectDb() const { return selectDb_.load(); }

    std::string authUser() {
        std::lock_guard<std::mutex> lock(mutex_);
        return authUser_;
    }

private:
    struct state {
        std::map<std::string, std::string> values;
        std::map<std::string, std::map<std::string, std::string>> hashes;
        std::map<std::string, std::deque<std::string>> lists;
    };

    void run() {
        while (!stop_.load()) {
            pollfd descriptor{};
            descriptor.fd = listenFd_;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 20);
            if (ready <= 0) {
                continue;
            }
            sockaddr_in peer{};
            socklen_t peerLength = static_cast<socklen_t>(sizeof(peer));
            const int client = ::accept(
                listenFd_, reinterpret_cast<sockaddr*>(&peer), &peerLength);
            if (client < 0) {
                continue;
            }
            handleConnection(client);
            (void)::close(client);
        }
    }

    void handleConnection(int fd) {
        state& store = store_;
        std::string pending;
        for (;;) {
            for (;;) {
                std::vector<std::string> args;
                size_t consumed = 0;
                bool malformed = false;
                if (!tryParseCommand(pending, args, &consumed, &malformed)) {
                    if (malformed) {
                        return;
                    }
                    break;
                }
                pending.erase(0, consumed);
                bool closeAfter = false;
                const std::string reply =
                    processCommand(args, store, &closeAfter);
                if (!reply.empty() && !sendAllFd(fd, reply)) {
                    return;
                }
                if (closeAfter) {
                    return;
                }
            }
            if (pending.size() > 8u * 1024u * 1024u) {
                return;
            }
            pollfd descriptor{};
            descriptor.fd = fd;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 20);
            if (ready == 0) {
                if (stop_.load()) {
                    return;
                }
                continue;
            }
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return;
            }
            char buffer[4096];
            const ssize_t got = ::recv(fd, buffer, sizeof(buffer), 0);
            if (got < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return;
            }
            if (got == 0) {
                return;
            }
            pending.append(buffer, static_cast<size_t>(got));
        }
    }

    std::string processCommand(const std::vector<std::string>& args,
                               state& store, bool* closeAfter) {
        if (args.empty()) {
            return respError("ERR empty command");
        }
        const std::string name = upperAscii(args[0]);
        if (name == "AUTH") {
            if (args.size() != 2 && args.size() != 3) {
                return respError("ERR wrong number of arguments");
            }
            const std::string& password =
                args.size() == 3 ? args[2] : args[1];
            if (args.size() == 3) {
                std::lock_guard<std::mutex> lock(mutex_);
                authUser_ = args[1];
            }
            authCount_.fetch_add(1);
            if (password == "wrong") {
                return respError("ERR invalid password");
            }
            return respSimple("OK");
        }
        if (name == "SELECT") {
            long long db = -1;
            if (args.size() != 2 || !parseSigned(args[1], &db)) {
                return respError("ERR invalid DB index");
            }
            selectDb_.store(static_cast<int>(db));
            return respSimple("OK");
        }
        if (name == "PING") {
            if (args.size() == 1) {
                return respSimple("PONG");
            }
            if (args.size() == 2) {
                return respBulk(args[1]);
            }
            return respError("ERR wrong number of arguments");
        }
        if (name == "SET") {
            if (args.size() < 3) {
                return respError("ERR wrong number of arguments");
            }
            bool nx = false;
            bool xx = false;
            for (size_t i = 3; i < args.size(); ++i) {
                const std::string option = upperAscii(args[i]);
                if (option == "NX") {
                    nx = true;
                } else if (option == "XX") {
                    xx = true;
                } else if (option == "EX" || option == "PX") {
                    if (i + 1 >= args.size()) {
                        return respError("ERR syntax error");
                    }
                    ++i;
                }
            }
            const bool exists =
                store.values.find(args[1]) != store.values.end();
            if ((nx && exists) || (xx && !exists)) {
                return "$-1\r\n";
            }
            store.values[args[1]] = args[2];
            return respSimple("OK");
        }
        if (name == "SETEX" || name == "PSETEX") {
            if (args.size() != 4) {
                return respError("ERR wrong number of arguments");
            }
            store.values[args[1]] = args[3];
            return respSimple("OK");
        }
        if (name == "GET") {
            if (args.size() != 2) {
                return respError("ERR wrong number of arguments");
            }
            const auto it = store.values.find(args[1]);
            if (it == store.values.end()) {
                return "$-1\r\n";
            }
            return respBulk(it->second);
        }
        if (name == "DEL") {
            long long removed = 0;
            for (size_t i = 1; i < args.size(); ++i) {
                removed += static_cast<long long>(
                    store.values.erase(args[i]));
            }
            return respInt(removed);
        }
        if (name == "EXISTS") {
            long long found = 0;
            for (size_t i = 1; i < args.size(); ++i) {
                if (store.values.find(args[i]) != store.values.end()) {
                    ++found;
                }
            }
            return respInt(found);
        }
        if (name == "INCR" || name == "DECR" || name == "INCRBY" ||
            name == "DECRBY") {
            if (args.size() < 2) {
                return respError("ERR wrong number of arguments");
            }
            long long delta = 0;
            if (name == "INCR") {
                delta = 1;
            } else if (name == "DECR") {
                delta = -1;
            } else {
                if (args.size() != 3 || !parseSigned(args[2], &delta)) {
                    return respError("ERR value is not an integer");
                }
                if (name == "DECRBY") {
                    delta = -delta;
                }
            }
            long long current = 0;
            const auto it = store.values.find(args[1]);
            if (it != store.values.end()) {
                if (!parseSigned(it->second, &current)) {
                    return respError("ERR value is not an integer");
                }
            }
            current += delta;
            store.values[args[1]] = std::to_string(current);
            return respInt(current);
        }
        if (name == "MSET") {
            if (args.size() < 3 || ((args.size() - 1) % 2) != 0) {
                return respError("ERR wrong number of arguments");
            }
            for (size_t i = 1; i + 1 < args.size(); i += 2) {
                store.values[args[i]] = args[i + 1];
            }
            return respSimple("OK");
        }
        if (name == "MGET") {
            std::vector<std::string> items;
            for (size_t i = 1; i < args.size(); ++i) {
                const auto it = store.values.find(args[i]);
                items.push_back(it == store.values.end()
                                    ? std::string("$-1\r\n")
                                    : respBulk(it->second));
            }
            return respArray(items);
        }
        if (name == "HSET") {
            if (args.size() < 4 || ((args.size() - 2) % 2) != 0) {
                return respError("ERR wrong number of arguments");
            }
            long long added = 0;
            auto& hash = store.hashes[args[1]];
            for (size_t i = 2; i + 1 < args.size(); i += 2) {
                if (hash.find(args[i]) == hash.end()) {
                    ++added;
                }
                hash[args[i]] = args[i + 1];
            }
            return respInt(added);
        }
        if (name == "HGET") {
            if (args.size() != 3) {
                return respError("ERR wrong number of arguments");
            }
            const auto hit = store.hashes.find(args[1]);
            if (hit == store.hashes.end()) {
                return "$-1\r\n";
            }
            const auto field = hit->second.find(args[2]);
            if (field == hit->second.end()) {
                return "$-1\r\n";
            }
            return respBulk(field->second);
        }
        if (name == "HGETALL") {
            if (args.size() != 2) {
                return respError("ERR wrong number of arguments");
            }
            std::vector<std::string> items;
            const auto hit = store.hashes.find(args[1]);
            if (hit != store.hashes.end()) {
                for (const auto& entry : hit->second) {
                    items.push_back(respBulk(entry.first));
                    items.push_back(respBulk(entry.second));
                }
            }
            return respArray(items);
        }
        if (name == "LPUSH") {
            if (args.size() < 3) {
                return respError("ERR wrong number of arguments");
            }
            auto& list = store.lists[args[1]];
            for (size_t i = 2; i < args.size(); ++i) {
                list.push_front(args[i]);
            }
            return respInt(static_cast<long long>(list.size()));
        }
        if (name == "RPOP") {
            if (args.size() != 2) {
                return respError("ERR wrong number of arguments");
            }
            const auto hit = store.lists.find(args[1]);
            if (hit == store.lists.end() || hit->second.empty()) {
                return "$-1\r\n";
            }
            const std::string value = hit->second.back();
            hit->second.pop_back();
            return respBulk(value);
        }
        if (name == "LRANGE") {
            long long start = 0;
            long long stop = 0;
            if (args.size() != 4 || !parseSigned(args[2], &start) ||
                !parseSigned(args[3], &stop)) {
                return respError("ERR wrong number of arguments");
            }
            const auto hit = store.lists.find(args[1]);
            if (hit == store.lists.end() || hit->second.empty()) {
                return "*0\r\n";
            }
            const long long size =
                static_cast<long long>(hit->second.size());
            if (start < 0) {
                start += size;
            }
            if (stop < 0) {
                stop += size;
            }
            if (start < 0) {
                start = 0;
            }
            if (stop >= size) {
                stop = size - 1;
            }
            std::vector<std::string> items;
            if (start <= stop && start < size) {
                for (long long i = start; i <= stop; ++i) {
                    items.push_back(
                        respBulk(hit->second[static_cast<size_t>(i)]));
                }
            }
            return respArray(items);
        }
        if (name == "PUBLISH") {
            if (args.size() != 3) {
                return respError("ERR wrong number of arguments");
            }
            return respInt(1);
        }
        if (name == "SUBSCRIBE" || name == "PSUBSCRIBE") {
            if (args.size() < 2) {
                return respError("ERR wrong number of arguments");
            }
            const std::string kind =
                name == "SUBSCRIBE" ? "subscribe" : "psubscribe";
            const std::vector<std::string> items = {
                respBulk(kind), respBulk(args[1]), respInt(1)
            };
            return respArray(items);
        }
        if (name == "SLOW") {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            return respSimple("OK");
        }
        if (name == "ABORT") {
            *closeAfter = true;
            return std::string();
        }
        if (name == "BAD") {
            return "!oops\r\n";
        }
        return respError("ERR unknown command");
    }

    int listenFd_ = -1;
    uint16_t port_ = 0;
    state store_;
    std::atomic<bool> stop_{false};
    std::thread thread_;
    std::atomic<int> authCount_{0};
    std::atomic<int> selectDb_{-1};
    std::mutex mutex_;
    std::string authUser_;
};

void testCodec() {
    ftl::string wire;
    const char binaryValue[] = {'a', '\0', 'b'};
    ftl::string binaryString(binaryValue, 3);
    redisArg args[3] = {redisArg("SET"), redisArg("key"),
                        redisArg(binaryString)};
    check(redisEncodeArgs(&wire, args, 3) == redisStatus::ok,
          "encode command args");
    const std::string expected(
        "*3\r\n$3\r\nSET\r\n$3\r\nkey\r\n$3\r\na\0b\r\n", 31u);
    check(toStd(wire) == expected, "encode command bytes");

    redisValue decoded;
    usize consumed = 0;
    check(decodeBytes(toStd(wire), &decoded, &consumed) == redisStatus::ok,
          "decode command array");
    check(consumed == wire.size(), "decode command consumed");
    check(decoded.type == redisType::array && decoded.elements.size() == 3 &&
              decoded.elements[0].text == "SET" &&
              decoded.elements[2].text.size() == 3 &&
              decoded.elements[2].text.data()[1] == '\0',
          "decode command content");

    ftl::string variadic;
    check(redisEncodeCommand(&variadic, "PING", "hello") == redisStatus::ok,
          "variadic encode");
    check(toStd(variadic) == "*2\r\n$4\r\nPING\r\n$5\r\nhello\r\n",
          "variadic encode bytes");

    struct sample {
        const char* bytes;
        redisType type;
    };
    const sample samples[] = {
        {"+OK\r\n", redisType::simpleString},
        {"-ERR boom\r\n", redisType::errorString},
        {":123\r\n", redisType::integer},
        {":-9223372036854775808\r\n", redisType::integer},
        {"$5\r\nhello\r\n", redisType::bulkString},
        {"$0\r\n\r\n", redisType::bulkString},
        {"$-1\r\n", redisType::nullBulk},
        {"*2\r\n+OK\r\n:7\r\n", redisType::array},
        {"*-1\r\n", redisType::nullArray},
        {"*0\r\n", redisType::array},
        {"_\r\n", redisType::nullValue},
        {"#t\r\n", redisType::boolean},
        {"#f\r\n", redisType::boolean},
        {",1.5\r\n", redisType::doubleValue},
        {",-inf\r\n", redisType::doubleValue},
        {",nan\r\n", redisType::doubleValue},
        {"%2\r\n+a\r\n:1\r\n+b\r\n:2\r\n", redisType::map},
        {"~2\r\n+a\r\n+b\r\n", redisType::set},
        {">3\r\n+message\r\n$2\r\nch\r\n$2\r\nhi\r\n", redisType::push},
        {"=9\r\ntxt:hello\r\n", redisType::verbatimString},
        {"!5\r\nerror\r\n", redisType::blobError},
    };
    for (const sample& item : samples) {
        const std::string text(item.bytes);
        redisValue value;
        const redisStatus status = redisDecodeExact(
            reinterpret_cast<const u8*>(text.data()), text.size(), &value);
        check(status == redisStatus::ok && value.type == item.type,
              "decode sample type");
    }

    redisValue integerValue;
    (void)decodeBytes(":-9223372036854775808\r\n", &integerValue);
    check(integerValue.number == (-9223372036854775807ll - 1ll),
          "parse min int64");

    redisValue binaryBulk;
    (void)decodeBytes(std::string("$3\r\na\0b\r\n", 9u), &binaryBulk);
    check(binaryBulk.text.size() == 3 && binaryBulk.text.data()[0] == 'a' &&
              binaryBulk.text.data()[1] == '\0' &&
              binaryBulk.text.data()[2] == 'b',
          "binary bulk preserved");

    redisValue nested;
    (void)decodeBytes("*2\r\n*1\r\n$1\r\nx\r\n*0\r\n", &nested);
    check(nested.type == redisType::array && nested.elements.size() == 2 &&
              nested.elements[0].type == redisType::array &&
              nested.elements[0].elements[0].text == "x" &&
              nested.elements[1].type == redisType::array &&
              nested.elements[1].elements.size() == 0,
          "nested arrays");

    redisValue boolTrue;
    (void)decodeBytes("#t\r\n", &boolTrue);
    check(boolTrue.type == redisType::boolean && boolTrue.number == 1,
          "bool true");
    redisValue doubleNan;
    (void)decodeBytes(",nan\r\n", &doubleNan);
    check(doubleNan.type == redisType::doubleValue &&
              doubleNan.real != doubleNan.real,
          "double nan");
    redisValue doubleOne;
    (void)decodeBytes(",1.5\r\n", &doubleOne);
    check(doubleOne.real == 1.5, "double value");
    redisValue verbatim;
    (void)decodeBytes("=9\r\ntxt:hello\r\n", &verbatim);
    check(verbatim.type == redisType::verbatimString &&
              verbatim.format == "txt" && verbatim.text == "hello",
          "verbatim payload");

    redisValue blobError;
    (void)decodeBytes("!5\r\nerror\r\n", &blobError);
    check(blobError.type == redisType::blobError &&
              blobError.text == "error" && blobError.isError(),
          "blob error");

    redisValue okValue;
    (void)decodeBytes("+OK\r\n", &okValue);
    check(okValue.isOk(), "isOk");

    const char* malformed[] = {
        "+OK\n",
        "+OK\rX",
        ":abc\r\n",
        ":9223372036854775808\r\n",
        ":-9223372036854775809\r\n",
        ":+1\r\n",
        ":\r\n",
        "$abc\r\n",
        "?what\r\n",
        "#x\r\n",
        "#tt\r\n",
        "_x\r\n",
        "=4\r\nabcd\r\n",
        "$3\r\nabcXX",
    };
    for (const char* text : malformed) {
        const std::string bytes(text);
        redisValue value;
        const redisStatus status = decodeBytes(bytes, &value);
        check(status != redisStatus::ok &&
                  status != redisStatus::incomplete,
              "malformed rejected");
    }

    redisValue negative;
    check(decodeBytes("$-2\r\n", &negative) == redisStatus::negativeLength,
          "negative bulk length");
    check(decodeBytes("*-2\r\n", &negative) == redisStatus::negativeLength,
          "negative array length");
    check(decodeBytes("%-1\r\n", &negative) == redisStatus::negativeLength,
          "negative map length");
    check(decodeBytes("+OK", &negative) == redisStatus::incomplete,
          "incomplete simple");
    check(decodeBytes("+OK", &negative) == redisStatus::incomplete,
          "incomplete simple repeat");
    check(decodeBytes("$3\r\nab\r\n", &negative) == redisStatus::incomplete,
          "incomplete bulk body");
    check(decodeBytes("$3\r\nabc\r\n", &negative) == redisStatus::ok,
          "complete bulk body");

    check(decodeBytes("$-1\r\n$1\r\nx\r\n", &negative) == redisStatus::ok,
          "decode allows trailing");
    redisValue trailing;
    const std::string trailingBytes = "+OK\r\n+EXTRA\r\n";
    check(redisDecodeExact(
              reinterpret_cast<const u8*>(trailingBytes.data()),
              trailingBytes.size(), &trailing) == redisStatus::trailingData,
          "trailing garbage");

    redisLimits limits;
    limits.maxBulkSize = 4;
    check(decodeBytes("$5\r\nhello\r\n", &negative, nullptr, limits) ==
              redisStatus::tooLarge,
          "bulk limit");
    limits = redisLimits{};
    limits.maxArrayLength = 2;
    check(decodeBytes("*3\r\n:1\r\n:2\r\n:3\r\n", &negative, nullptr,
                      limits) == redisStatus::tooLarge,
          "array limit");
    limits = redisLimits{};
    limits.maxArrayLength = 4;
    check(decodeBytes("%3\r\n+a\r\n:1\r\n", &negative, nullptr, limits) ==
              redisStatus::tooLarge,
          "map element limit");
    limits = redisLimits{};
    limits.maxNesting = 2;
    check(decodeBytes("*1\r\n*1\r\n*1\r\n:1\r\n", &negative, nullptr,
                      limits) == redisStatus::tooDeep,
          "nesting limit");
    limits = redisLimits{};
    limits.maxInlineLength = 4;
    check(decodeBytes("+hello\r\n", &negative, nullptr, limits) ==
              redisStatus::tooLarge,
          "inline limit");
    check(decodeBytes("+abcde", &negative, nullptr, limits) ==
              redisStatus::tooLarge,
          "inline limit incomplete");

    const std::string partialSource =
        "*3\r\n+OK\r\n$5\r\nhello\r\n%1\r\n+k\r\n#t\r\n";
    redisValue full;
    check(decodeBytes(partialSource, &full) == redisStatus::ok &&
              full.type == redisType::array &&
              full.elements.size() == 3 &&
              full.elements[2].type == redisType::map &&
              full.elements[2].elements.size() == 2 &&
              full.elements[2].elements[1].type == redisType::boolean,
          "partial source full decode");
    for (size_t cut = 0; cut < partialSource.size(); ++cut) {
        redisValue partial;
        const redisStatus status = decodeBytes(
            partialSource.substr(0, cut), &partial);
        check(status == redisStatus::incomplete, "partial feed incomplete");
    }

    redisValue roundMap;
    roundMap.type = redisType::map;
    redisValue keyValue;
    keyValue.type = redisType::bulkString;
    keyValue.text = "k";
    redisValue intValue;
    intValue.type = redisType::integer;
    intValue.number = 42;
    (void)roundMap.elements.push_back(keyValue);
    (void)roundMap.elements.push_back(intValue);
    const std::string mapWire = encodeValue(roundMap);
    redisValue mapDecoded;
    check(decodeBytes(mapWire, &mapDecoded) == redisStatus::ok &&
              sameValue(roundMap, mapDecoded),
          "map roundtrip");

    redisValue verbatimEnc;
    verbatimEnc.type = redisType::verbatimString;
    verbatimEnc.format = "txt";
    verbatimEnc.text = "abc";
    const std::string verbatimWire = encodeValue(verbatimEnc);
    check(verbatimWire == "=7\r\ntxt:abc\r\n", "verbatim encode");
    redisValue verbatimDec;
    check(decodeBytes(verbatimWire, &verbatimDec) == redisStatus::ok &&
              sameValue(verbatimEnc, verbatimDec),
          "verbatim roundtrip");

    redisValue doubleEnc;
    doubleEnc.type = redisType::doubleValue;
    doubleEnc.real = 1.5;
    redisValue doubleDec;
    check(decodeBytes(encodeValue(doubleEnc), &doubleDec) == redisStatus::ok &&
              doubleDec.real == 1.5,
          "double roundtrip");

    redisValue nullEnc;
    nullEnc.type = redisType::nullBulk;
    check(encodeValue(nullEnc) == "$-1\r\n", "null bulk encode");
    nullEnc.type = redisType::nullArray;
    check(encodeValue(nullEnc) == "*-1\r\n", "null array encode");
    nullEnc.type = redisType::nullValue;
    check(encodeValue(nullEnc) == "_\r\n", "null value encode");

    redisValue badSimple;
    badSimple.type = redisType::simpleString;
    badSimple.text = "a\r\nb";
    ftl::string badWire;
    check(redisEncodeValue(&badWire, badSimple) ==
              redisStatus::invalidArgument,
          "simple CRLF rejected");

    redisValue oddMap;
    oddMap.type = redisType::map;
    (void)oddMap.elements.push_back(keyValue);
    check(redisEncodeValue(&badWire, oddMap) == redisStatus::invalidArgument,
          "odd map rejected");

    ftl::string noArgs;
    check(redisEncodeArgs(&noArgs, nullptr, 0u) ==
              redisStatus::invalidArgument,
          "empty args rejected");
}

void testDoubleParsing() {
    struct doubleCase {
        const char* text;
        const char* reference;
    };
    const doubleCase cases[] = {
        {"12345678901234567890", "12345678901234567890"},
        {"0.00000000000000000001", "1e-20"},
        {"1e-20", "1e-20"},
        {"1.5e10", "1.5e10"},
        {"-3.2E-4", "-3.2E-4"},
        {"+2.5", "2.5"},
        {"0", "0"},
        {"-0", "-0.0"},
        {"0.0", "0"},
        {"000123.4500", "123.45"},
        {"1e308", "1e308"},
        {"1.7976931348623157e308", "1.7976931348623157e308"},
        {"1e309", "1e309"},
        {"-1e309", "-1e309"},
        {"5e-324", "5e-324"},
        {"1e-400", "1e-400"},
        {"1.2345678901234567890123456789e5",
         "1.2345678901234567890123456789e5"},
        {"999999999999999999999999999999999999",
         "999999999999999999999999999999999999"},
        {"0.1", "0.1"},
        {"1e-45", "1e-45"},
        {"3.14159265358979323846", "3.14159265358979323846"},
        {".5", ".5"},
        {"5.", "5."},
    };
    for (const doubleCase& item : cases) {
        const std::string line =
            std::string(",") + item.text + "\r\n";
        redisValue value;
        const redisStatus status = decodeBytes(line, &value);
        const double expected = std::strtod(item.reference, nullptr);
        check(status == redisStatus::ok &&
                  value.type == redisType::doubleValue,
              "double parse ok");
        if (expected != expected) {
            check(value.real != value.real, "double nan match");
        } else {
            check(value.real == expected, "double value matches strtod");
        }
    }

    const char* specials[] = {"inf", "+inf", "-inf", "nan", "NaN", "-nan"};
    for (const char* text : specials) {
        const std::string line = std::string(",") + text + "\r\n";
        redisValue value;
        const redisStatus status = decodeBytes(line, &value);
        check(status == redisStatus::ok &&
                  value.type == redisType::doubleValue,
              "double special parse");
        const double expected = std::strtod(text, nullptr);
        if (expected != expected) {
            check(value.real != value.real, "double special nan");
        } else {
            check(value.real == expected, "double special value");
        }
    }

    redisValue precise;
    check(decodeBytes(",12345678901234567890\r\n", &precise) ==
              redisStatus::ok &&
              precise.real == 1.2345678901234567e19,
          "double 20 digit precision");
    redisValue small;
    check(decodeBytes(",0.00000000000000000001\r\n", &small) ==
              redisStatus::ok &&
              small.real == 1e-20,
          "double tiny fractional precision");

    redisValue doubleEnc;
    doubleEnc.type = redisType::doubleValue;
    doubleEnc.real = 1.2345678901234567e19;
    redisValue doubleDec;
    check(decodeBytes(encodeValue(doubleEnc), &doubleDec) ==
              redisStatus::ok &&
              doubleDec.real == doubleEnc.real,
          "double large encode roundtrip");

    const char* malformedDoubles[] = {
        ".", "e10", "1e", "1e+", "1e-", "1..2", "1.2.3", "--1", "++1",
        "infx", "nanx", " 1", "1 ", "1,2", "+", "-", "1e--2", "1e2x",
        "abc"
    };
    for (const char* text : malformedDoubles) {
        const std::string line = std::string(",") + text + "\r\n";
        redisValue value;
        check(decodeBytes(line, &value) == redisStatus::malformed,
              "malformed double rejected");
    }
}

void testClient() {
    respTestServer server;
    redisClient client;
    client.set.host("127.0.0.1").port(server.port()).timeout(2000);
    check(client.connect() == redisStatus::ok, "connect");
    check(client.isConnected(), "isConnected");

    redisReply reply = client.ping();
    check(reply.ok() && reply.value.type == redisType::simpleString &&
              reply.value.text == "PONG",
          "ping PONG");
    reply = client.ping("hello");
    check(reply.ok() && reply.value.type == redisType::bulkString &&
              reply.value.text == "hello",
          "ping message");

    reply = client.set("key", "value");
    check(reply.ok() && reply.value.isOk(), "set command");
    reply = client.get("key");
    check(reply.ok() && reply.value.type == redisType::bulkString &&
              reply.value.text == "value",
          "get value");
    reply = client.get("missing");
    check(reply.ok() && reply.value.isNull() &&
              reply.value.type == redisType::nullBulk,
          "get missing null");

    redisSetOptions options;
    options.exSeconds = 100;
    reply = client.set("k2", "v2", options);
    check(reply.ok() && reply.value.isOk(), "set with ex");
    options = redisSetOptions{};
    options.pxMilliseconds = 5000;
    options.nx = true;
    reply = client.set("k2", "v3", options);
    check(reply.ok() && reply.value.isNull(), "set nx existing null");
    options = redisSetOptions{};
    options.xx = true;
    reply = client.set("missingxx", "v", options);
    check(reply.ok() && reply.value.isNull(), "set xx missing null");
    options = redisSetOptions{};
    options.exSeconds = 10;
    options.pxMilliseconds = 10;
    reply = client.set("bad", "bad", options);
    check(reply.status == redisStatus::invalidArgument, "set ex+px invalid");

    reply = client.setex("k3", 60, "v3");
    check(reply.ok() && reply.value.isOk(), "setex");
    reply = client.psetex("k4", 60000, "v4");
    check(reply.ok() && reply.value.isOk(), "psetex");

    reply = client.del("key", "k2");
    check(reply.ok() && reply.value.type == redisType::integer &&
              reply.value.number == 2,
          "del count");
    reply = client.exists("k3", "k4", "missing");
    check(reply.ok() && reply.value.number == 2, "exists count");

    reply = client.incr("counter");
    check(reply.ok() && reply.value.number == 1, "incr");
    reply = client.incrBy("counter", 5);
    check(reply.ok() && reply.value.number == 6, "incrBy");
    reply = client.decr("counter");
    check(reply.ok() && reply.value.number == 5, "decr");
    reply = client.decrBy("counter", 2);
    check(reply.ok() && reply.value.number == 3, "decrBy");

    reply = client.mset("a", "1", "b", "2");
    check(reply.ok() && reply.value.isOk(), "mset");
    reply = client.mset("a", "1", "b");
    check(reply.status == redisStatus::invalidArgument, "mset odd rejected");
    reply = client.mget("a", "b", "none");
    check(reply.ok() && reply.value.type == redisType::array &&
              reply.value.elements.size() == 3 &&
              reply.value.elements[0].text == "1" &&
              reply.value.elements[1].text == "2" &&
              reply.value.elements[2].type == redisType::nullBulk,
          "mget array");

    reply = client.hset("hash", "f1", "v1");
    check(reply.ok() && reply.value.number == 1, "hset new");
    reply = client.hset("hash", "f2", "v2");
    check(reply.ok() && reply.value.number == 1, "hset second");
    reply = client.hget("hash", "f2");
    check(reply.ok() && reply.value.text == "v2", "hget");
    reply = client.hgetall("hash");
    check(reply.ok() && reply.value.type == redisType::array &&
              reply.value.elements.size() == 4 &&
              reply.value.elements[0].text == "f1" &&
              reply.value.elements[1].text == "v1",
          "hgetall");

    reply = client.lpush("list", "a", "b", "c");
    check(reply.ok() && reply.value.number == 3, "lpush");
    reply = client.rpop("list");
    check(reply.ok() && reply.value.text == "a", "rpop");
    reply = client.lrange("list", 0, -1);
    check(reply.ok() && reply.value.type == redisType::array &&
              reply.value.elements.size() == 2 &&
              reply.value.elements[0].text == "c" &&
              reply.value.elements[1].text == "b",
          "lrange");

    reply = client.publish("chan", "msg");
    check(reply.ok() && reply.value.number == 1, "publish");
    reply = client.subscribe("chan");
    check(reply.ok() && reply.value.type == redisType::array &&
              reply.value.elements.size() == 3 &&
              reply.value.elements[0].text == "subscribe" &&
              reply.value.elements[1].text == "chan",
          "subscribe reply");
    check(client.sendCommand("SUBSCRIBE", "chan") == redisStatus::ok,
          "send subscribe for receivePush");
    redisReply push = client.receivePush();
    check(push.ok() && push.value.type == redisType::array &&
              push.value.elements.size() == 3,
          "receivePush");

    const char binaryKeyBytes[] = {'k', '\0', 'e', 'y'};
    const char binaryValBytes[] = {'v', '\0', '\r', '\n', '\xff'};
    ftl::string binaryKey(binaryKeyBytes, 4);
    ftl::string binaryVal(binaryValBytes, 5);
    reply = client.set(redisArg(binaryKey), redisArg(binaryVal));
    check(reply.ok() && reply.value.isOk(), "binary set");
    reply = client.get(redisArg(binaryKey));
    check(reply.ok() && reply.value.type == redisType::bulkString &&
              reply.value.text.size() == 5 &&
              reply.value.text.data()[1] == '\0' &&
              reply.value.text.data()[2] == '\r' &&
              reply.value.text.data()[4] == static_cast<char>(0xff),
          "binary get");

    std::string large(200000u, 'x');
    for (size_t i = 0; i < large.size(); ++i) {
        large[i] = static_cast<char>('a' + (i % 26u));
    }
    ftl::string largeValue = toFtl(large);
    reply = client.set("large", redisArg(largeValue));
    check(reply.ok() && reply.value.isOk(), "large set");
    reply = client.get("large");
    check(reply.ok() && reply.value.type == redisType::bulkString &&
              reply.value.text.size() == 200000u &&
              toStd(reply.value.text) == large,
          "large get");

    check(client.sendCommand("SET", "p1", "v1") == redisStatus::ok,
          "pipeline send set");
    check(client.sendCommand("GET", "p1") == redisStatus::ok,
          "pipeline send get");
    check(client.sendCommand("INCR", "pc") == redisStatus::ok,
          "pipeline send incr");
    redisReply p1 = client.readReply();
    redisReply p2 = client.readReply();
    redisReply p3 = client.readReply();
    check(p1.ok() && p1.value.isOk(), "pipeline reply set");
    check(p2.ok() && p2.value.text == "v1", "pipeline reply get");
    check(p3.ok() && p3.value.type == redisType::integer &&
              p3.value.number == 1,
          "pipeline reply incr");

    reply = client.command("SET", "x", "y");
    check(reply.ok(), "command variadic");
    client.close();
    check(!client.isConnected(), "closed state");
    reply = client.ping();
    check(reply.status == redisStatus::notConnected, "command not connected");

    redisClient authClient;
    authClient.set.host("localhost").port(server.port()).timeout(2000)
        .username("user").password("secret").database(2);
    check(authClient.connect() == redisStatus::ok, "auth connect");
    check(server.authCount() == 1, "auth called");
    check(server.authUser() == "user", "auth username");
    check(server.selectDb() == 2, "select called");
    check(authClient.ping().ok(), "auth ping");
    authClient.close();

    redisClient badAuth;
    badAuth.set.host("127.0.0.1").port(server.port()).timeout(2000)
        .password("wrong");
    check(badAuth.connect() == redisStatus::authFailed, "auth failure");
    check(!badAuth.isConnected(), "auth failure closes");

    redisClient slow;
    slow.set.host("127.0.0.1").port(server.port()).timeout(2000)
        .readTimeout(80);
    check(slow.connect() == redisStatus::ok, "slow connect");
    reply = slow.command("SLOW");
    check(reply.status == redisStatus::timeout, "read timeout");
    slow.close();

    redisClient abortClient;
    abortClient.set.host("127.0.0.1").port(server.port()).timeout(2000);
    check(abortClient.connect() == redisStatus::ok, "abort connect");
    check(abortClient.sendCommand("ABORT") == redisStatus::ok,
          "abort send");
    reply = abortClient.readReply();
    check(reply.status == redisStatus::closed, "abort closed");
    abortClient.close();

    redisClient badServer;
    badServer.set.host("127.0.0.1").port(server.port()).timeout(2000);
    check(badServer.connect() == redisStatus::ok, "bad reply connect");
    reply = badServer.command("BAD");
    check(reply.status == redisStatus::malformed, "malformed server reply");
    badServer.close();

    redisClient limited;
    limited.set.host("127.0.0.1").port(server.port()).timeout(2000)
        .maxBulkSize(1000);
    check(limited.connect() == redisStatus::ok, "limited connect");
    reply = limited.command("GET", "large");
    check(reply.status == redisStatus::tooLarge, "client max bulk limit");
    limited.close();

    redisClient badHost;
    badHost.set.host("127.0.0.1").port(1).timeout(150);
    const redisStatus refused = badHost.connect();
    check(refused == redisStatus::connectFailed ||
              refused == redisStatus::timeout,
          "connect refused");

    redisClient emptyHost;
    emptyHost.set.host("").timeout(100);
    check(emptyHost.connect() == redisStatus::invalidArgument,
          "empty host rejected");
}

} // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    testCodec();
    testDoubleParsing();
    testClient();
    std::printf("RedisTest: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
