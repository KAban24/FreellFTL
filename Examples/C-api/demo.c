/* Pure C smoke demo for the FTL C ABI. */

#include "C-api/ftlC.h"

#include <stdio.h>
#include <string.h>

static int gFailed = 0;

static void check(int condition, const char* message) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        gFailed = 1;
    }
}

typedef struct demoCounter {
    int value;
    ftlMutex* mutex;
} demoCounter;

static void incrementTask(void* context) {
    demoCounter* counter = (demoCounter*)context;
    ftlMutexLock(counter->mutex);
    counter->value++;
    ftlMutexUnlock(counter->mutex);
}

int main(void) {
    uint8_t digest[32];
    char hex[65];
    size_t hexLength = 0;
    const char* digestInput = "ftl-c-api";
    check(ftlCryptoSha256(digestInput, strlen(digestInput), digest) ==
              ftlStatusOk,
          "sha256 failed");
    check(ftlCryptoHexEncode(digest, 32, hex, 63, &hexLength) ==
              ftlStatusBufferTooSmall,
          "hex buffer limit was not enforced");
    check(hexLength == 0, "hex length was overwritten on error");
    check(ftlCryptoHexEncode(digest, 32, hex, sizeof(hex), &hexLength) ==
              ftlStatusOk &&
              hexLength == 64 && hex[64] == '\0',
          "hex encode failed");

    ftlBuffer* buffer = ftlBufferCreate(16);
    check(buffer != NULL, "buffer create failed");
    check(ftlBufferAppend(buffer, "abc", 3) == ftlStatusOk, "buffer append");
    check(ftlBufferSize(buffer) == 3, "buffer size");

    ftlHashMap* map = ftlHashMapCreate();
    check(map != NULL, "map create failed");
    check(ftlHashMapSet(map, "key", "value") == ftlStatusOk, "map set");
    ftlBufferClear(buffer);
    check(ftlHashMapGet(map, "key", buffer) == ftlStatusOk, "map get");
    check(ftlBufferSize(buffer) == 5, "map value size");

    ftlMutex* counterMutex = ftlMutexCreate();
    check(counterMutex != NULL, "counter mutex");
    demoCounter counter = {0, counterMutex};
    ftlWorkerPool* pool = ftlWorkerPoolCreate();
    check(pool != NULL, "pool create failed");
    check(ftlWorkerPoolSetWorkers(pool, 4) == ftlStatusOk, "pool workers");
    check(ftlWorkerPoolStart(pool) == ftlStatusOk, "pool start");
    for (int i = 0; i < 64; ++i) {
        check(ftlWorkerPoolSubmit(pool, incrementTask, &counter) ==
                  ftlStatusOk,
              "pool submit");
    }
    check(ftlWorkerPoolWait(pool) == ftlStatusOk, "pool wait");
    check(counter.value == 64, "pool executed all tasks");
    check(ftlWorkerPoolStop(pool) == ftlStatusOk, "pool stop");

    ftlNetServer* server = ftlNetServerCreate();
    ftlNetServer* client = ftlNetServerCreate();
    ftlNetConnect* target = ftlNetConnectCreate();
    ftlNetConnect* from = ftlNetConnectCreate();
    ftlNetPacket* outgoing = ftlNetPacketCreate();
    ftlNetPacket* incoming = ftlNetPacketCreate();
    ftlNetPacket* reply = ftlNetPacketCreate();
    check(server != NULL && client != NULL && target != NULL && from != NULL &&
              outgoing != NULL && incoming != NULL && reply != NULL,
          "net allocations");
    check(ftlNetServerSetIp(server, "127.0.0.1") == ftlStatusOk, "server ip");
    check(ftlNetServerSetPort(server, 0) == ftlStatusOk, "server port");
    check(ftlNetServerSetProtocol(server, ftlProtocolTcp) == ftlStatusOk,
          "server protocol");
    check(ftlNetServerSetWorkers(server, 2) == ftlStatusOk, "server workers");
    check(ftlNetServerStart(server) == ftlStatusOk, "server start");
    const uint16_t port = ftlNetServerBoundPort(server);
    check(port != 0, "server bound port");

    check(ftlNetConnectSetIp(target, "127.0.0.1") == ftlStatusOk, "target ip");
    check(ftlNetConnectSetPort(target, port) == ftlStatusOk, "target port");
    check(ftlNetConnectSetProtocol(target, ftlProtocolTcp) == ftlStatusOk,
          "target proto");
    check(ftlNetPacketSetData(outgoing, "ping", 4) == ftlStatusOk,
          "packet data");
    check(ftlNetServerSend(client, target, outgoing) == ftlStatusOk,
          "client send");
    check(ftlNetServerWaitAny(server, incoming, from, 3000) == ftlStatusOk,
          "server wait");
    check(ftlNetPacketSize(incoming) == 4 &&
              memcmp(ftlNetPacketData(incoming), "ping", 4) == 0,
          "packet payload");
    check(ftlNetPacketSetData(reply, "pong", 4) == ftlStatusOk, "reply data");
    check(ftlNetServerSend(server, from, reply) == ftlStatusOk, "server reply");
    check(ftlNetServerWait(client, target, incoming, 3000) == ftlStatusOk,
          "client wait");
    check(ftlNetPacketSize(incoming) == 4 &&
              memcmp(ftlNetPacketData(incoming), "pong", 4) == 0,
          "reply payload");

    ftlNetPacketDestroy(reply);
    ftlNetPacketDestroy(incoming);
    ftlNetPacketDestroy(outgoing);
    ftlNetConnectDestroy(from);
    ftlNetConnectDestroy(target);
    ftlNetServerDestroy(client);
    ftlNetServerDestroy(server);
    ftlWorkerPoolDestroy(pool);
    ftlMutexDestroy(counterMutex);
    ftlHashMapDestroy(map);
    ftlBufferDestroy(buffer);

    if (gFailed != 0) {
        return 1;
    }
    printf("C API demo PASS\n");
    return 0;
}
