#ifndef FTL_C_NET_H
#define FTL_C_NET_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ftlProtocol {
    ftlProtocolInvalid = 0,
    ftlProtocolTcp = 1,
    ftlProtocolUdp = 2,
    ftlProtocolIpc = 3,
    ftlProtocolTls = 4,
    ftlProtocolHttps = 5,
    ftlProtocolHttp = 6,
    ftlProtocolQuic = 7,
    ftlProtocolWs = 8,
    ftlProtocolWss = 9
} ftlProtocol;

typedef enum ftlCryptoAlgorithm {
    ftlCryptoAlgorithmNone = 0,
    ftlCryptoAlgorithmSha256 = 1,
    ftlCryptoAlgorithmSha512 = 2,
    ftlCryptoAlgorithmBlake3 = 3,
    ftlCryptoAlgorithmAes256Gcm = 4,
    ftlCryptoAlgorithmChaCha20Poly1305 = 5
} ftlCryptoAlgorithm;

typedef struct ftlNetServer ftlNetServer;
typedef struct ftlNetConnect ftlNetConnect;
typedef struct ftlNetPacket ftlNetPacket;

typedef struct ftlNetStats {
    uint64_t packetsSent;
    uint64_t packetsReceived;
    uint64_t bytesSent;
    uint64_t bytesReceived;
    uint64_t peers;
    uint64_t errors;
} ftlNetStats;

const char* ftlProtocolName(ftlProtocol value);
int ftlProtocolSupported(ftlProtocol value);

ftlNetServer* ftlNetServerCreate(void);
void ftlNetServerDestroy(ftlNetServer* server);
ftlStatus ftlNetServerSetIp(ftlNetServer* server, const char* ip);
ftlStatus ftlNetServerSetPort(ftlNetServer* server, uint16_t port);
ftlStatus ftlNetServerSetProtocol(ftlNetServer* server, ftlProtocol value);
ftlStatus ftlNetServerSetPath(ftlNetServer* server, const char* path);
ftlStatus ftlNetServerSetWorkers(ftlNetServer* server, uint32_t count);
ftlStatus ftlNetServerSetBacklog(ftlNetServer* server, int32_t backlog);
ftlStatus ftlNetServerSetTimeout(ftlNetServer* server, uint32_t timeoutMs);
ftlStatus ftlNetServerSetMaxPacket(ftlNetServer* server, uint32_t bytes);
ftlStatus ftlNetServerSetReusePort(ftlNetServer* server, int enabled);
ftlStatus ftlNetServerSetTcpNoDelay(ftlNetServer* server, int enabled);
ftlStatus ftlNetServerStart(ftlNetServer* server);
ftlStatus ftlNetServerStop(ftlNetServer* server);
int ftlNetServerUpdate(ftlNetServer* server);
int ftlNetServerIsRunning(const ftlNetServer* server);
uint16_t ftlNetServerBoundPort(const ftlNetServer* server);
uint32_t ftlNetServerPeerCount(const ftlNetServer* server);
ftlStatus ftlNetServerPeer(const ftlNetServer* server, uint32_t index,
                           ftlNetConnect* outConnect);
ftlStatus ftlNetServerStats(const ftlNetServer* server, ftlNetStats* outStats);

ftlNetConnect* ftlNetConnectCreate(void);
void ftlNetConnectDestroy(ftlNetConnect* connect);
ftlStatus ftlNetConnectSetIp(ftlNetConnect* connect, const char* ip);
ftlStatus ftlNetConnectSetPort(ftlNetConnect* connect, uint16_t port);
ftlStatus ftlNetConnectSetProtocol(ftlNetConnect* connect, ftlProtocol value);
ftlStatus ftlNetConnectSetPath(ftlNetConnect* connect, const char* path);
ftlStatus ftlNetConnectSetTimeout(ftlNetConnect* connect, uint32_t timeoutMs);
int ftlNetConnectIsValid(const ftlNetConnect* connect);
uint64_t ftlNetConnectSessionId(const ftlNetConnect* connect);

ftlNetPacket* ftlNetPacketCreate(void);
void ftlNetPacketDestroy(ftlNetPacket* packet);
void ftlNetPacketClear(ftlNetPacket* packet);
ftlStatus ftlNetPacketSetData(ftlNetPacket* packet, const void* data, size_t size);
ftlStatus ftlNetPacketSetString(ftlNetPacket* packet, const char* text);
const void* ftlNetPacketData(const ftlNetPacket* packet);
size_t ftlNetPacketSize(const ftlNetPacket* packet);
ftlStatus ftlNetPacketSetType(ftlNetPacket* packet, uint16_t value);
uint16_t ftlNetPacketType(const ftlNetPacket* packet);
ftlStatus ftlNetPacketSetFlags(ftlNetPacket* packet, uint8_t value);
uint8_t ftlNetPacketFlags(const ftlNetPacket* packet);
ftlStatus ftlNetPacketSetCrypto(ftlNetPacket* packet, ftlCryptoAlgorithm algorithm,
                                const void* key, size_t keySize,
                                const void* nonce, size_t nonceSize);
ftlCryptoAlgorithm ftlNetPacketCrypto(const ftlNetPacket* packet);
ftlStatus ftlNetPacketLastStatus(const ftlNetPacket* packet);

ftlStatus ftlNetServerOpen(ftlNetServer* server, const ftlNetConnect* target);
ftlStatus ftlNetServerClose(ftlNetServer* server, const ftlNetConnect* target);
ftlStatus ftlNetServerSend(ftlNetServer* server, const ftlNetConnect* target,
                           const ftlNetPacket* packet);
ftlStatus ftlNetServerWait(ftlNetServer* server, const ftlNetConnect* target,
                           ftlNetPacket* packet, uint32_t timeoutMs);
int ftlNetServerCheck(ftlNetServer* server, const ftlNetConnect* target,
                      ftlNetPacket* packet);
ftlStatus ftlNetServerWaitAny(ftlNetServer* server, ftlNetPacket* packet,
                              ftlNetConnect* outFrom, uint32_t timeoutMs);
int ftlNetServerCheckAny(ftlNetServer* server, ftlNetPacket* packet,
                         ftlNetConnect* outFrom);

#ifdef __cplusplus
}
#endif

#endif
