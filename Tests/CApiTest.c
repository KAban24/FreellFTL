#include "C-api/ftlC.h"

#include <stdio.h>
#include <string.h>

static int gFailures = 0;

#define CHECK(expr)                                                          \
    do {                                                                     \
        if (!(expr)) {                                                       \
            fprintf(stderr, "CApiTest FAIL %s:%d: %s\n", __FILE__, __LINE__, \
                    #expr);                                                  \
            ++gFailures;                                                     \
        }                                                                    \
    } while (0)

typedef struct taskCounter {
    int value;
    ftlMutex* mutex;
} taskCounter;

static void countTask(void* context) {
    taskCounter* counter = (taskCounter*)context;
    ftlMutexLock(counter->mutex);
    counter->value++;
    ftlMutexUnlock(counter->mutex);
}

static void testBaseAndMemory(void) {
    CHECK(ftlApiVersionMajor() == FTL_C_API_VERSION_MAJOR);
    CHECK(strcmp(ftlStatusName(ftlStatusOk), "ok") == 0);
    CHECK(strcmp(ftlStatusName(ftlStatusCryptoError), "cryptoError") == 0);

    uint8_t* bytes = (uint8_t*)ftlAllocZeroed(64, 16);
    CHECK(bytes != NULL);
    CHECK(((size_t)bytes % 16u) == 0u);
    for (int i = 0; i < 64; ++i) {
        CHECK(bytes[i] == 0u);
    }
    for (int i = 0; i < 64; ++i) {
        bytes[i] = (uint8_t)i;
    }
    bytes = (uint8_t*)ftlRealloc(bytes, 64, 128, 16);
    CHECK(bytes != NULL);
    for (int i = 0; i < 64; ++i) {
        CHECK(bytes[i] == (uint8_t)i);
    }
    ftlFree(bytes);
    CHECK(ftlAlloc(8, 3) == NULL);
    CHECK(ftlAlloc(0, 16) == NULL);

    ftlAllocStats stats;
    CHECK(ftlAllocStatsGet(&stats) == ftlStatusOk);
    CHECK(ftlAllocValidate() != 0);
}

static void testBuffersAndContainers(void) {
    ftlBuffer* buffer = ftlBufferCreate(4);
    CHECK(buffer != NULL);
    CHECK(ftlBufferEmpty(buffer));
    CHECK(ftlBufferAppend(buffer, "hello", 5) == ftlStatusOk);
    CHECK(ftlBufferSize(buffer) == 5);
    CHECK(memcmp(ftlBufferData(buffer), "hello", 5) == 0);
    CHECK(ftlBufferAppendByte(buffer, '!') == ftlStatusOk);
    CHECK(memcmp(ftlBufferData(buffer), "hello!", 6) == 0);
    CHECK(ftlBufferResize(buffer, 2) == ftlStatusOk);
    CHECK(ftlBufferSize(buffer) == 2);
    ftlBufferClear(buffer);
    CHECK(ftlBufferEmpty(buffer));

    ftlBuffer* selfBuffer = ftlBufferCreate(16);
    CHECK(selfBuffer != NULL);
    CHECK(ftlBufferAppend(selfBuffer, "0123456789abcdef", 16) == ftlStatusOk);
    CHECK(ftlBufferAppend(selfBuffer, ftlBufferData(selfBuffer),
                          ftlBufferSize(selfBuffer)) == ftlStatusOk);
    CHECK(ftlBufferSize(selfBuffer) == 32);
    CHECK(memcmp(ftlBufferData(selfBuffer),
                 "0123456789abcdef0123456789abcdef", 32) == 0);

    ftlString* text = ftlStringCreate("abc");
    CHECK(text != NULL);
    CHECK(strcmp(ftlStringCStr(text), "abc") == 0);
    CHECK(ftlStringAppend(text, "-def") == ftlStatusOk);
    CHECK(ftlStringSize(text) == 7);
    CHECK(strcmp(ftlStringCStr(text), "abc-def") == 0);
    CHECK(ftlStringSetN(text, "a\0b", 3) == ftlStatusOk);
    CHECK(ftlStringSize(text) == 3);
    CHECK(memcmp(ftlStringData(text), "a\0b", 3) == 0);
    ftlStringClear(text);
    CHECK(ftlStringEmpty(text));

    ftlVector* vector = ftlVectorCreate(sizeof(int), NULL, NULL, NULL);
    CHECK(vector != NULL);
    for (int i = 0; i < 100; ++i) {
        CHECK(ftlVectorPushBack(vector, &i) == ftlStatusOk);
    }
    CHECK(ftlVectorSize(vector) == 100);
    CHECK(*(const int*)ftlVectorAtConst(vector, 42) == 42);
    *(int*)ftlVectorAt(vector, 42) = 7;
    CHECK(*(const int*)ftlVectorAtConst(vector, 42) == 7);
    CHECK(ftlVectorAtConst(vector, 100) == NULL);
    CHECK(ftlVectorPopBack(vector) == ftlStatusOk);
    CHECK(ftlVectorSize(vector) == 99);
    ftlVector* aliasVector = ftlVectorCreate(sizeof(int), NULL, NULL, NULL);
    CHECK(aliasVector != NULL);
    for (int i = 0; i < 8; ++i) {
        CHECK(ftlVectorPushBack(aliasVector, &i) == ftlStatusOk);
    }
    CHECK(ftlVectorPushBack(aliasVector, ftlVectorAt(aliasVector, 0)) ==
          ftlStatusOk);
    CHECK(ftlVectorSize(aliasVector) == 9);
    CHECK(*(const int*)ftlVectorAtConst(aliasVector, 8) == 0);
    ftlVectorDestroy(aliasVector);
    ftlVectorClear(vector);
    CHECK(ftlVectorSize(vector) == 0);

    ftlHashMap* map = ftlHashMapCreate();
    CHECK(map != NULL);
    CHECK(ftlHashMapSize(map) == 0);
    CHECK(ftlHashMapSet(map, "one", "1") == ftlStatusOk);
    CHECK(ftlHashMapSet(map, "two", "22") == ftlStatusOk);
    CHECK(ftlHashMapSet(map, "one", "111") == ftlStatusOk);
    CHECK(ftlHashMapSize(map) == 2);
    CHECK(ftlHashMapContains(map, "one") == 1);
    CHECK(ftlHashMapContainsN(map, "t\0x", 3) == 0);
    ftlBufferClear(buffer);
    CHECK(ftlHashMapGet(map, "one", buffer) == ftlStatusOk);
    CHECK(ftlBufferSize(buffer) == 3);
    CHECK(memcmp(ftlBufferData(buffer), "111", 3) == 0);
    CHECK(ftlHashMapGet(map, "missing", buffer) == ftlStatusNotFound);
    CHECK(ftlHashMapRemove(map, "two") == ftlStatusOk);
    CHECK(ftlHashMapRemove(map, "two") == ftlStatusNotFound);
    CHECK(ftlHashMapSize(map) == 1);
    ftlHashMapClear(map);
    CHECK(ftlHashMapSize(map) == 0);

    ftlRingBuffer* ring = ftlRingBufferCreate(8);
    CHECK(ring != NULL);
    CHECK(ftlRingBufferCapacity(ring) == 8);
    for (uint8_t i = 0; i < 8; ++i) {
        CHECK(ftlRingBufferTryPush(ring, i) == 1);
    }
    CHECK(ftlRingBufferFull(ring) == 1);
    CHECK(ftlRingBufferTryPush(ring, 9) == 0);
    uint8_t value = 0;
    CHECK(ftlRingBufferTryPop(ring, &value) == 1 && value == 0);
    CHECK(ftlRingBufferSize(ring) == 7);
    ftlRingBufferClear(ring);
    CHECK(ftlRingBufferEmpty(ring) == 1);

    ftlRingBufferDestroy(ring);
    ftlHashMapDestroy(map);
    ftlVectorDestroy(vector);
    ftlStringDestroy(text);
    ftlBufferDestroy(selfBuffer);
    ftlBufferDestroy(buffer);
}

static void testCrypto(void) {
    uint8_t digest[32];
    CHECK(ftlCryptoSha256("abc", 3, digest) == ftlStatusOk);
    const uint8_t expected[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
        0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
        0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    CHECK(memcmp(digest, expected, 32) == 0);

    uint8_t digest512[64];
    CHECK(ftlCryptoSha512("abc", 3, digest512) == ftlStatusOk);
    CHECK(ftlCryptoBlake3("abc", 3, digest) == ftlStatusOk);
    CHECK(ftlCryptoRandom(digest, sizeof(digest)) == ftlStatusOk);

    char hex[65];
    size_t hexLength = 0;
    CHECK(ftlCryptoHexEncode(expected, 32, hex, sizeof(hex), &hexLength) ==
          ftlStatusOk);
    CHECK(hexLength == 64 && hex[64] == '\0');
    CHECK(strncmp(hex, "ba7816bf", 8) == 0);
    char b64[64];
    size_t b64Length = 0;
    CHECK(ftlCryptoBase64Encode((const uint8_t*)"hello", 5, b64, sizeof(b64),
                                &b64Length) == ftlStatusOk);
    CHECK(b64Length == 8 && strcmp(b64, "aGVsbG8=") == 0);

    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t plaintext[14] = "secret-packet";
    uint8_t ciphertext[14];
    uint8_t tag[16];
    uint8_t opened[14];
    for (int i = 0; i < 32; ++i) {
        key[i] = (uint8_t)(i * 7 + 1);
    }
    for (int i = 0; i < 12; ++i) {
        nonce[i] = (uint8_t)(i * 3 + 2);
    }
    CHECK(ftlCryptoAes256GcmSeal(key, nonce, "aad", 3, plaintext, 13,
                                 ciphertext, tag) == ftlStatusOk);
    CHECK(memcmp(ciphertext, plaintext, 13) != 0);
    CHECK(ftlCryptoAes256GcmOpen(key, nonce, "aad", 3, ciphertext, 13, tag,
                                 opened) == ftlStatusOk);
    CHECK(memcmp(opened, plaintext, 13) == 0);
    tag[0] ^= 1u;
    CHECK(ftlCryptoAes256GcmOpen(key, nonce, "aad", 3, ciphertext, 13, tag,
                                 opened) != ftlStatusOk);

    CHECK(ftlCryptoChaCha20Poly1305Seal(key, nonce, "aad", 3, plaintext, 13,
                                        ciphertext, tag) == ftlStatusOk);
    CHECK(ftlCryptoChaCha20Poly1305Open(key, nonce, "aad", 3, ciphertext, 13,
                                        tag, opened) == ftlStatusOk);
    CHECK(memcmp(opened, plaintext, 13) == 0);
}

static void threadTask(void* context) {
    int* value = (int*)context;
    *value = 42;
}

static void testMutexAndThread(void) {
    ftlMutex* mutex = ftlMutexCreate();
    CHECK(mutex != NULL);
    ftlMutexLock(mutex);
    CHECK(ftlMutexTryLock(mutex) == 0);
    ftlMutexUnlock(mutex);
    CHECK(ftlMutexTryLock(mutex) == 1);
    ftlMutexUnlock(mutex);
    ftlMutexDestroy(mutex);

    int value = 0;
    ftlThread* thread = ftlThreadCreate(threadTask, &value);
    CHECK(thread != NULL);
    CHECK(ftlThreadJoin(thread) == ftlStatusOk);
    CHECK(value == 42);
    ftlThreadDestroy(thread);
    CHECK(ftlThreadHardwareCount() >= 1u);
}

static void testWorkerPool(void) {
    ftlMutex* counterMutex = ftlMutexCreate();
    CHECK(counterMutex != NULL);
    taskCounter counter = {0, counterMutex};
    ftlWorkerPool* pool = ftlWorkerPoolCreate();
    CHECK(pool != NULL);
    CHECK(ftlWorkerPoolSetWorkers(pool, 4) == ftlStatusOk);
    CHECK(ftlWorkerPoolSetQueue(pool, 1024) == ftlStatusOk);
    CHECK(ftlWorkerPoolSetAutoStart(pool, 0) == ftlStatusOk);
    CHECK(ftlWorkerPoolSubmit(pool, countTask, &counter) ==
          ftlStatusNotRunning);
    CHECK(ftlWorkerPoolStart(pool) == ftlStatusOk);
    CHECK(ftlWorkerPoolIsRunning(pool) == 1);
    CHECK(ftlWorkerPoolWorkers(pool) == 4);
    for (int i = 0; i < 512; ++i) {
        CHECK(ftlWorkerPoolSubmit(pool, countTask, &counter) == ftlStatusOk);
    }
    CHECK(ftlWorkerPoolWait(pool) == ftlStatusOk);
    CHECK(counter.value == 512);
    ftlPoolStats stats;
    CHECK(ftlWorkerPoolStats(pool, &stats) == ftlStatusOk);
    CHECK(stats.submitted >= 512u && stats.executed >= 512u);
    CHECK(stats.active == 0u && stats.queued == 0u);
    CHECK(stats.workers == 4u);
    CHECK(ftlWorkerPoolStop(pool) == ftlStatusOk);
    CHECK(ftlWorkerPoolIsRunning(pool) == 0);
    CHECK(ftlWorkerPoolStart(pool) == ftlStatusOk);
    CHECK(ftlWorkerPoolStop(pool) == ftlStatusOk);
    ftlWorkerPoolDestroy(pool);
    ftlMutexDestroy(counterMutex);
}

#ifndef FTL_C_TEST_DIR
#define FTL_C_TEST_DIR "."
#endif

static void testFs(void) {
    char path[512];
    char renamed[512];
    snprintf(path, sizeof(path), "%s/ftl_c_api_test.tmp", FTL_C_TEST_DIR);
    snprintf(renamed, sizeof(renamed), "%s/ftl_c_api_test2.tmp",
             FTL_C_TEST_DIR);
    ftlFsRemove(path);
    ftlFsRemove(renamed);
    CHECK(ftlFsWriteFile(path, "hello", 5) == ftlStatusOk);
    CHECK(ftlFsAppendFile(path, " world", 6) == ftlStatusOk);
    char data[32];
    size_t readSize = 0;
    memset(data, 0, sizeof(data));
    CHECK(ftlFsReadFile(path, data, sizeof(data), &readSize) == ftlStatusOk);
    CHECK(readSize == 11 && memcmp(data, "hello world", 11) == 0);
    ftlFileInfo info;
    CHECK(ftlFsStat(path, &info) == ftlStatusOk);
    CHECK(info.size == 11 && info.isRegular == 1 && info.isDirectory == 0);
    int exists = 0;
    CHECK(ftlFsExists(path, &exists) == ftlStatusOk && exists == 1);
    CHECK(ftlFsRename(path, renamed) == ftlStatusOk);
    CHECK(ftlFsRemove(renamed) == ftlStatusOk);
    CHECK(ftlFsExists(path, &exists) == ftlStatusOk && exists == 0);
}

static void testNet(void) {
    CHECK(ftlProtocolSupported(ftlProtocolTcp) == 1);
    CHECK(ftlProtocolSupported(ftlProtocolUdp) == 1);
#if defined(_WIN32) || defined(__EMSCRIPTEN__)
    CHECK(ftlProtocolSupported(ftlProtocolIpc) == 0);
#else
    CHECK(ftlProtocolSupported(ftlProtocolIpc) == 1);
#endif
    CHECK(ftlProtocolSupported(ftlProtocolHttps) == 0);
    CHECK(strcmp(ftlProtocolName(ftlProtocolTcp), "tcp") == 0);

    ftlNetServer* server = ftlNetServerCreate();
    ftlNetServer* client = ftlNetServerCreate();
    ftlNetConnect* target = ftlNetConnectCreate();
    ftlNetConnect* from = ftlNetConnectCreate();
    ftlNetPacket* out = ftlNetPacketCreate();
    ftlNetPacket* in = ftlNetPacketCreate();
    CHECK(server && client && target && from && out && in);
    CHECK(ftlNetPacketSetCrypto(in, (ftlCryptoAlgorithm)99, NULL, 0u, NULL,
                                0u) == ftlStatusInvalidArgument);
    CHECK(ftlNetServerSetProtocol(server, ftlProtocolHttps) == ftlStatusOk);
    CHECK(ftlNetServerStart(server) == ftlStatusNotSupported);
    CHECK(ftlNetServerSetProtocol(server, ftlProtocolTcp) == ftlStatusOk);
    CHECK(ftlNetServerSetIp(server, "127.0.0.1") == ftlStatusOk);
    CHECK(ftlNetServerSetPort(server, 0) == ftlStatusOk);
    CHECK(ftlNetServerSetWorkers(server, 2) == ftlStatusOk);
    CHECK(ftlNetServerStart(server) == ftlStatusOk);
    const uint16_t port = ftlNetServerBoundPort(server);
    CHECK(port != 0);

    CHECK(ftlNetConnectSetIp(target, "127.0.0.1") == ftlStatusOk);
    CHECK(ftlNetConnectSetPort(target, port) == ftlStatusOk);
    CHECK(ftlNetConnectSetProtocol(target, ftlProtocolTcp) == ftlStatusOk);
    CHECK(ftlNetConnectIsValid(target) == 1);
    CHECK(ftlNetPacketSetType(out, 7) == ftlStatusOk);
    CHECK(ftlNetPacketSetFlags(out, 3) == ftlStatusOk);
    CHECK(ftlNetPacketSetData(out, "hello-net", 9) == ftlStatusOk);
    CHECK(ftlNetPacketSetCrypto(out, ftlCryptoAlgorithmSha256, NULL, 0u, NULL,
                                0u) == ftlStatusOk);
    CHECK(ftlNetServerSend(client, target, out) == ftlStatusOk);
    CHECK(ftlNetServerWaitAny(server, in, from, 3000) == ftlStatusOk);
    CHECK(ftlNetPacketSize(in) == 9);
    CHECK(memcmp(ftlNetPacketData(in), "hello-net", 9) == 0);
    CHECK(ftlNetPacketType(in) == 7);
    CHECK(ftlNetPacketFlags(in) == 3);

    CHECK(ftlNetPacketSetData(in, "reply", 5) == ftlStatusOk);
    CHECK(ftlNetPacketSetCrypto(in, ftlCryptoAlgorithmNone, NULL, 0u, NULL, 0u) ==
          ftlStatusOk);
    CHECK(ftlNetServerSend(server, from, in) == ftlStatusOk);
    CHECK(ftlNetServerWait(client, target, in, 3000) == ftlStatusOk);
    CHECK(ftlNetPacketSize(in) == 5);
    CHECK(memcmp(ftlNetPacketData(in), "reply", 5) == 0);

    CHECK(ftlNetServerCheck(client, target, in) == 0);

    uint8_t key[32];
    uint8_t wrongKey[32];
    uint8_t nonce[12];
    for (int i = 0; i < 32; ++i) {
        key[i] = (uint8_t)(i + 1);
        wrongKey[i] = (uint8_t)(i + 2);
    }
    for (int i = 0; i < 12; ++i) {
        nonce[i] = (uint8_t)(i + 3);
    }
    CHECK(ftlNetPacketSetData(out, "secret", 6) == ftlStatusOk);
    CHECK(ftlNetPacketSetCrypto(out, ftlCryptoAlgorithmChaCha20Poly1305, key,
                                sizeof(key), nonce, sizeof(nonce)) ==
          ftlStatusOk);
    CHECK(ftlNetServerSend(client, target, out) == ftlStatusOk);
    CHECK(ftlNetPacketSetCrypto(in, ftlCryptoAlgorithmChaCha20Poly1305,
                                wrongKey, sizeof(wrongKey), NULL, 0u) ==
          ftlStatusOk);
    CHECK(ftlNetServerWaitAny(server, in, from, 3000) ==
          ftlStatusCryptoError);
    CHECK(ftlNetPacketLastStatus(in) == ftlStatusCryptoError);

    CHECK(ftlNetPacketSetData(out, "secret2", 7) == ftlStatusOk);
    CHECK(ftlNetServerSend(client, target, out) == ftlStatusOk);
    for (int i = 0; i < 2000; ++i) {
        if (ftlNetServerCheckAny(server, in, from) != 0) {
            break;
        }
        if (ftlNetPacketLastStatus(in) != ftlStatusWouldBlock) {
            break;
        }
        ftlTimeSleepNs(1000000u);
    }
    CHECK(ftlNetPacketLastStatus(in) == ftlStatusCryptoError);
    CHECK(ftlNetServerCheckAny(server, in, from) == 0);
    CHECK(ftlNetPacketLastStatus(in) == ftlStatusWouldBlock);

    ftlNetStats stats;
    CHECK(ftlNetServerStats(server, &stats) == ftlStatusOk);
    CHECK(stats.packetsReceived >= 1u && stats.packetsSent >= 1u);
    CHECK(ftlNetServerPeerCount(server) >= 1u);
    ftlNetConnect* peer = ftlNetConnectCreate();
    CHECK(ftlNetServerPeer(server, 0, peer) == ftlStatusOk);
    CHECK(ftlNetConnectIsValid(peer) == 1);
    ftlNetConnectDestroy(peer);

    CHECK(ftlNetServerStop(server) == ftlStatusOk);
    CHECK(ftlNetServerStop(client) == ftlStatusOk);
    ftlNetPacketDestroy(in);
    ftlNetPacketDestroy(out);
    ftlNetConnectDestroy(from);
    ftlNetConnectDestroy(target);
    ftlNetServerDestroy(client);
    ftlNetServerDestroy(server);
}

typedef struct mockNetDriver {
    uint8_t frame[4096];
    size_t frameSize;
    size_t readOffset;
    int closed;
} mockNetDriver;

static int32_t mockNetTx(void* context, const void* data, size_t size) {
    mockNetDriver* driver = (mockNetDriver*)context;
    if (size > sizeof(driver->frame) || driver->frameSize != 0u) {
        return -1;
    }
    memcpy(driver->frame, data, size);
    driver->frameSize = size;
    driver->readOffset = 0u;
    return (int32_t)size;
}

static int32_t mockNetRx(void* context, void* out, size_t capacity) {
    mockNetDriver* driver = (mockNetDriver*)context;
    if (driver->readOffset >= driver->frameSize) {
        return 0;
    }
    size_t available = driver->frameSize - driver->readOffset;
    size_t take = available < capacity ? available : capacity;
    memcpy(out, driver->frame + driver->readOffset, take);
    driver->readOffset += take;
    if (driver->readOffset == driver->frameSize) {
        driver->frameSize = 0u;
        driver->readOffset = 0u;
    }
    return (int32_t)take;
}

static int32_t mockNetPoll(void* context, uint32_t timeoutMs) {
    mockNetDriver* driver = (mockNetDriver*)context;
    (void)timeoutMs;
    return driver->frameSize != 0u ? 1 : 0;
}

static void mockNetClose(void* context) {
    mockNetDriver* driver = (mockNetDriver*)context;
    driver->closed = 1;
}

static void testOsNetDriver(void) {
    mockNetDriver driver;
    memset(&driver, 0, sizeof(driver));
    ftlOsNetBinding binding;
    memset(&binding, 0, sizeof(binding));
    binding.driverCtx = &driver;
    binding.ops.tx = mockNetTx;
    binding.ops.rx = mockNetRx;
    binding.ops.poll = mockNetPoll;
    binding.ops.close = mockNetClose;
    binding.mtu = 1500u;
    binding.mac[0] = 0x02u;
    binding.mac[5] = 0x01u;

    ftlOsNetServer* net = ftlOsNetServerCreate();
    CHECK(net != NULL);
    CHECK(ftlOsNetServerSetDriver(net, &binding) == ftlStatusOk);
    CHECK(ftlOsNetServerSetPort(net, 8080u) == ftlStatusOk);
    CHECK(ftlOsNetServerSetMtu(net, 1500u) == ftlStatusOk);
    CHECK(ftlOsNetServerSetWorkers(net, 1u) == ftlStatusNotSupported);
    CHECK(ftlOsNetServerSetBacklog(net, 4u) == ftlStatusNotSupported);
    CHECK(ftlOsNetServerStart(net) == ftlStatusOk);
    CHECK(ftlOsNetServerIsRunning(net) == 1);

    ftlOsNetEndpoint target;
    target.ipv4Host = 0x7F000001u;
    target.port = 8080u;
    target.proto = 6u;
    const char payload[] = "driver-packet";
    CHECK(ftlOsNetServerSetMtu(net, 64u) == ftlStatusOk);
    char oversized[300];
    memset(oversized, 'x', sizeof(oversized));
    CHECK(ftlOsNetServerSendPacket(net, &target, 17u, 5u, oversized,
                                   sizeof(oversized)) == ftlStatusIoError);
    CHECK(ftlOsNetServerSetMtu(net, 1500u) == ftlStatusOk);
    CHECK(ftlOsNetServerSendPacket(net, &target, 17u, 5u, payload,
                                   sizeof(payload) - 1u) == ftlStatusOk);

    ftlOsNetEndpoint from;
    uint16_t type = 0u;
    uint8_t flags = 0u;
    char received[64];
    size_t receivedSize = 0u;
    CHECK(ftlOsNetServerWaitAny(net, &from, &type, &flags, received, 2u,
                                &receivedSize, 1000u) ==
          ftlStatusBufferTooSmall);
    CHECK(receivedSize == sizeof(payload) - 1u);

    ftlOsNetEndpoint otherTarget;
    otherTarget.ipv4Host = 10u;
    otherTarget.port = 20u;
    otherTarget.proto = 30u;
    receivedSize = 999u;
    CHECK(ftlOsNetServerWaitPacket(net, &otherTarget, &from, &type, &flags,
                                   received, sizeof(received), &receivedSize,
                                   0u) == ftlStatusWouldBlock);
    CHECK(receivedSize == 0u);

    CHECK(ftlOsNetServerCheckAny(net, &from, &type, &flags, received,
                                 sizeof(received), &receivedSize) == 1);
    CHECK(from.ipv4Host == target.ipv4Host && from.port == target.port &&
          from.proto == target.proto);
    CHECK(type == 17u && flags == 5u);
    CHECK(receivedSize == sizeof(payload) - 1u &&
          memcmp(received, payload, receivedSize) == 0);
    CHECK(ftlOsNetServerCheckAny(net, &from, &type, &flags, received,
                                 sizeof(received), &receivedSize) == 0);

    CHECK(ftlOsNetServerSendPacket(net, &target, 18u, 1u, payload,
                                   sizeof(payload) - 1u) == ftlStatusOk);
    receivedSize = 0u;
    CHECK(ftlOsNetServerWaitAny(net, &from, &type, &flags, NULL,
                                sizeof(received), &receivedSize, 1000u) ==
          ftlStatusInvalidArgument);
    CHECK(receivedSize == sizeof(payload) - 1u);
    CHECK(ftlOsNetServerWaitAny(net, &from, &type, &flags, received,
                                sizeof(received), &receivedSize, 1000u) ==
          ftlStatusOk);
    CHECK(receivedSize == sizeof(payload) - 1u &&
          memcmp(received, payload, receivedSize) == 0);

    CHECK(ftlOsNetServerStop(net) == ftlStatusOk);
    CHECK(driver.closed == 1);
    ftlOsNetServerDestroy(net);
}

static void osThreadTask(void* context) {
    int* value = (int*)context;
    *value = 77;
}

typedef struct detachContext {
    int done;
    ftlMutex* mutex;
} detachContext;

static void osDetachTask(void* context) {
    detachContext* state = (detachContext*)context;
    ftlTimeSleepNs(2000000u);
    ftlMutexLock(state->mutex);
    state->done = 1;
    ftlMutexUnlock(state->mutex);
}

static void testOs(void) {
    ftlOsPlatform* platform = ftlOsPlatformCreate();
    CHECK(platform != NULL);
    CHECK(ftlOsPlatformUseHostBackend(platform) == ftlStatusOk);
    CHECK(ftlOsPlatformIsValid(platform) == 1);
    void* block = ftlOsPlatformAlloc(platform, 128, 16);
    CHECK(block != NULL);
    block = ftlOsPlatformRealloc(platform, block, 128, 256, 16);
    CHECK(block != NULL);
    ftlOsPlatformFree(platform, block);
    void* mutex = ftlOsPlatformSyncCreate(platform);
    CHECK(mutex != NULL);
    ftlOsPlatformSyncLock(platform, mutex);
    ftlOsPlatformSyncUnlock(platform, mutex);
    ftlOsPlatformSyncDestroy(platform, mutex);
    for (size_t alignment = 32u; alignment <= 1024u; alignment *= 2u) {
        void* aligned = ftlOsPlatformRealloc(platform, NULL, 0u, 64u,
                                             alignment);
        CHECK(aligned != NULL);
        CHECK(((size_t)aligned % alignment) == 0u);
        memset(aligned, 0x5A, 64u);
        aligned = ftlOsPlatformRealloc(platform, aligned, 64u, 128u,
                                       alignment);
        CHECK(aligned != NULL);
        CHECK(((size_t)aligned % alignment) == 0u);
        const uint8_t* bytes = (const uint8_t*)aligned;
        int intact = 1;
        for (int i = 0; i < 64; ++i) {
            if (bytes[i] != 0x5A) {
                intact = 0;
                break;
            }
        }
        CHECK(intact == 1);
        ftlOsPlatformFree(platform, aligned);
    }
    const uint64_t before = ftlOsPlatformNowNs(platform);
    ftlOsPlatformSleepNs(platform, 1000000u);
    const uint64_t after = ftlOsPlatformNowNs(platform);
    CHECK(after > before);
    int threadValue = 0;
    void* threadHandle = NULL;
    CHECK(ftlOsPlatformThreadStart(platform, osThreadTask, &threadValue,
                                   &threadHandle) == ftlStatusOk);
    CHECK(threadHandle != NULL);
    CHECK(ftlOsPlatformThreadJoin(platform, threadHandle) == ftlStatusOk);
    CHECK(threadValue == 77);
    ftlOsPlatformThreadYield(platform);
    uint64_t globalNow = 0;
    CHECK(ftlTimeNowNs(&globalNow) == ftlStatusOk && globalNow != 0u);
    CHECK(ftlTimeSleepNs(1000u) == ftlStatusOk);

    ftlMutex* detachMutex = ftlMutexCreate();
    CHECK(detachMutex != NULL);
    detachContext detachState = {0, detachMutex};
    void* detachHandle = NULL;
    CHECK(ftlOsPlatformThreadStart(platform, osDetachTask, &detachState,
                                   &detachHandle) == ftlStatusOk);
    CHECK(detachHandle != NULL);
    ftlOsPlatformThreadDetach(platform, detachHandle);
    int detachDone = 0;
    for (int i = 0; i < 2000 && !detachDone; ++i) {
        ftlMutexLock(detachMutex);
        detachDone = detachState.done;
        ftlMutexUnlock(detachMutex);
        if (!detachDone) {
            ftlTimeSleepNs(1000000u);
        }
    }
    CHECK(detachDone == 1);
    ftlMutexDestroy(detachMutex);
    ftlOsPlatformDestroy(platform);

    static union {
        uint8_t bytes[8192];
        max_align_t alignment;
    } arenaStorage;
    ftlOsPlatform* freestanding = ftlOsPlatformCreate();
    CHECK(freestanding != NULL);
    CHECK(ftlOsPlatformUseFreestandingBackend(
              freestanding, arenaStorage.bytes, sizeof(arenaStorage.bytes)) ==
          ftlStatusOk);
    CHECK(ftlOsPlatformIsValid(freestanding) == 1);
    void* fsBlock = ftlOsPlatformAlloc(freestanding, 64, 16);
    CHECK(fsBlock != NULL);
    ftlOsPlatformFree(freestanding, fsBlock);
    void* fsMutex = ftlOsPlatformSyncCreate(freestanding);
    CHECK(fsMutex != NULL);
    ftlOsPlatformSyncLock(freestanding, fsMutex);
    ftlOsPlatformSyncUnlock(freestanding, fsMutex);
    ftlOsPlatformSyncDestroy(freestanding, fsMutex);
    ftlOsPlatformDestroy(freestanding);

    testOsNetDriver();
}

int main(void) {
    testBaseAndMemory();
    testBuffersAndContainers();
    testCrypto();
    testMutexAndThread();
    testWorkerPool();
    testFs();
    testNet();
    testOs();
    if (gFailures != 0) {
        fprintf(stderr, "CApiTest FAILED: %d\n", gFailures);
        return 1;
    }
    printf("CApiTest PASS\n");
    return 0;
}
