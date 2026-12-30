// Minimal freestanding init for loading the FTL kernel modules in QEMU.
// Компактный freestanding init для загрузки модулей FTL в QEMU.

typedef long i64;

constexpr i64 kSysRead = 0;
constexpr i64 kSysWrite = 1;
constexpr i64 kSysOpen = 2;
constexpr i64 kSysClose = 3;
constexpr i64 kSysPipe = 22;
constexpr i64 kSysNanosleep = 35;
constexpr i64 kSysFork = 57;
constexpr i64 kSysWait4 = 61;
constexpr i64 kSysKill = 62;
constexpr i64 kSysSetUid = 105;
constexpr i64 kSysMount = 165;
constexpr i64 kSysReboot = 169;
constexpr i64 kSysDeleteModule = 176;
constexpr i64 kSysExitGroup = 231;
constexpr i64 kSysFinitModule = 313;
constexpr i64 kOpenReadOnly = 0;
constexpr i64 kOpenReadWrite = 2;
constexpr i64 kDeleteNonBlock = 0x800;
constexpr i64 kOpenReadWriteNonBlock = 0x802;
constexpr i64 kRequestCapacity = 512;
constexpr i64 kResponseCapacity = 1024;
constexpr i64 kErrorAgain = 11;
constexpr i64 kSignalKill = 9;
constexpr i64 kUnprivilegedUid = 65534;
constexpr int kBurstCount = 32;

struct kernelTimespec {
    i64 tvSec;
    i64 tvNsec;
};

static inline i64 sysCall0(i64 n) {
    i64 r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(n)
                     : "rcx", "r11", "memory");
    return r;
}

static inline i64 sysCall1(i64 n, i64 a) {
    i64 r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(n), "D"(a)
                     : "rcx", "r11", "memory");
    return r;
}

static inline i64 sysCall2(i64 n, i64 a, i64 b) {
    i64 r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(n), "D"(a), "S"(b)
                     : "rcx", "r11", "memory");
    return r;
}

static inline i64 sysCall3(i64 n, i64 a, i64 b, i64 c) {
    i64 r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(n), "D"(a), "S"(b), "d"(c)
                     : "rcx", "r11", "memory");
    return r;
}

static inline i64 sysCall4(i64 n, i64 a, i64 b, i64 c, i64 d) {
    register i64 r10 __asm__("r10") = d;
    i64 r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10)
                     : "rcx", "r11", "memory");
    return r;
}

static inline i64 sysCall5(i64 n, i64 a, i64 b, i64 c, i64 d, i64 e) {
    register i64 r10 __asm__("r10") = d;
    register i64 r8 __asm__("r8") = e;
    i64 r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8)
                     : "rcx", "r11", "memory");
    return r;
}

static void putText(const char* text) {
    i64 length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    (void)sysCall3(kSysWrite, 1, reinterpret_cast<i64>(text), length);
}

static void putNumber(i64 value) {
    char buffer[32];
    int count = 0;
    if (value < 0) {
        putText("-");
        value = -value;
    }
    if (value == 0) {
        (void)sysCall3(kSysWrite, 1, reinterpret_cast<i64>("0"), 1);
        return;
    }
    while (value > 0) {
        buffer[count++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    }
    for (int i = 0; i < count / 2; ++i) {
        const char tmp = buffer[i];
        buffer[i] = buffer[count - 1 - i];
        buffer[count - 1 - i] = tmp;
    }
    (void)sysCall3(kSysWrite, 1, reinterpret_cast<i64>(buffer), count);
}

static i64 textLength(const char* text) {
    i64 length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

static bool textEquals(const char* left, const char* right) {
    i64 index = 0;
    while (left[index] != '\0' && right[index] != '\0') {
        if (left[index] != right[index]) {
            return false;
        }
        ++index;
    }
    return left[index] == right[index];
}

static bool textStartsWith(const char* text, const char* prefix) {
    i64 index = 0;
    while (prefix[index] != '\0') {
        if (text[index] != prefix[index]) {
            return false;
        }
        ++index;
    }
    return true;
}

static bool textContains(const char* text, const char* needle) {
    const i64 needleLength = textLength(needle);
    if (needleLength == 0) {
        return true;
    }
    for (i64 index = 0; text[index] != '\0'; ++index) {
        i64 matched = 0;
        while (matched < needleLength &&
               text[index + matched] == needle[matched]) {
            ++matched;
        }
        if (matched == needleLength) {
            return true;
        }
    }
    return false;
}

static void trimLineEnd(char* text) {
    i64 length = textLength(text);
    while (length > 0) {
        const char last = text[length - 1];
        if (last != '\n' && last != '\r' && last != ' ') {
            break;
        }
        --length;
        text[length] = '\0';
    }
}

static bool appendChars(char* buffer, i64& length, i64 capacity,
                        const char* text) {
    while (*text != '\0') {
        if (length + 1 >= capacity) {
            buffer[length] = '\0';
            return false;
        }
        buffer[length] = *text;
        ++length;
        ++text;
    }
    buffer[length] = '\0';
    return true;
}

static bool appendNumber(char* buffer, i64& length, i64 capacity, i64 value) {
    if (value < 0) {
        return false;
    }
    char digits[24];
    int count = 0;
    if (value == 0) {
        digits[count++] = '0';
    } else {
        while (value > 0) {
            digits[count++] = static_cast<char>('0' + (value % 10));
            value /= 10;
        }
    }
    while (count > 0) {
        --count;
        if (length + 1 >= capacity) {
            buffer[length] = '\0';
            return false;
        }
        buffer[length] = digits[count];
        ++length;
    }
    buffer[length] = '\0';
    return true;
}

static bool sendLine(i64 fd, char* buffer, i64 length) {
    if (!appendChars(buffer, length, kRequestCapacity, "\n")) {
        return false;
    }
    return sysCall3(kSysWrite, fd, reinterpret_cast<i64>(buffer), length) ==
           length;
}

static bool readLine(i64 fd, char* buffer, i64 capacity) {
    const i64 count =
        sysCall3(kSysRead, fd, reinterpret_cast<i64>(buffer), capacity - 1);
    if (count <= 0) {
        buffer[0] = '\0';
        return false;
    }
    buffer[count] = '\0';
    trimLineEnd(buffer);
    return true;
}

static bool requestLine(i64 fd, const char* line, char* response,
                        i64 responseCapacity) {
    char request[kRequestCapacity];
    i64 length = 0;
    if (!appendChars(request, length, kRequestCapacity, line)) {
        return false;
    }
    if (!sendLine(fd, request, length)) {
        return false;
    }
    return readLine(fd, response, responseCapacity);
}

static bool parseLeadingNumber(const char* text, i64& value, i64& nextIndex) {
    i64 index = 0;
    i64 result = 0;
    if (text[0] < '0' || text[0] > '9') {
        return false;
    }
    while (text[index] >= '0' && text[index] <= '9') {
        result = result * 10 + (text[index] - '0');
        ++index;
    }
    value = result;
    nextIndex = index;
    return true;
}

static bool failServer(const char* code) {
    putText("FTL_SERVER_QEMU_FAIL ");
    putText(code);
    putText("\n");
    return false;
}

static bool checkPing(i64 fd) {
    char response[kResponseCapacity];
    if (!requestLine(fd, "1 PING", response, kResponseCapacity)) {
        return failServer("ping");
    }
    if (!textStartsWith(response, "1 OK pong")) {
        return failServer("ping");
    }
    return true;
}

static bool checkExactLine(i64 fd, const char* request, const char* expected,
                           const char* code) {
    char response[kResponseCapacity];
    if (!requestLine(fd, request, response, kResponseCapacity)) {
        return failServer(code);
    }
    if (!textEquals(response, expected)) {
        return failServer(code);
    }
    return true;
}

static bool checkStats(i64 fd) {
    char response[kResponseCapacity];
    if (!requestLine(fd, "5 STATS", response, kResponseCapacity)) {
        return failServer("stats");
    }
    if (!textStartsWith(response, "5 OK")) {
        return failServer("stats");
    }
    if (!textContains(response, "keys=1")) {
        return failServer("stats");
    }
    if (!textContains(response, "workers=4")) {
        return failServer("stats");
    }
    return true;
}

static bool sendBurstPut(i64 fd) {
    for (int i = 0; i < kBurstCount; ++i) {
        char request[kRequestCapacity];
        i64 length = 0;
        const bool built =
            appendNumber(request, length, kRequestCapacity, 100 + i) &&
            appendChars(request, length, kRequestCapacity, " PUT burst") &&
            appendNumber(request, length, kRequestCapacity, i) &&
            appendChars(request, length, kRequestCapacity, " value") &&
            appendNumber(request, length, kRequestCapacity, i) &&
            appendChars(request, length, kRequestCapacity,
                        "-longer-than-sso");
        if (!built || !sendLine(fd, request, length)) {
            return false;
        }
    }
    return true;
}

static bool checkBurstPutResponses(i64 fd) {
    char seen[kBurstCount];
    for (int i = 0; i < kBurstCount; ++i) {
        seen[i] = 0;
    }
    for (int round = 0; round < kBurstCount; ++round) {
        char response[kResponseCapacity];
        if (!readLine(fd, response, kResponseCapacity)) {
            return failServer("burst_put_read");
        }
        i64 id = 0;
        i64 index = 0;
        if (!parseLeadingNumber(response, id, index)) {
            return failServer("burst_put_id");
        }
        if (id < 100 || id >= 100 + kBurstCount) {
            return failServer("burst_put_id");
        }
        const int slot = static_cast<int>(id - 100);
        if (seen[slot] != 0) {
            return failServer("burst_put_duplicate");
        }
        if (!textEquals(response + index, " OK")) {
            return failServer("burst_put_response");
        }
        seen[slot] = 1;
    }
    for (int i = 0; i < kBurstCount; ++i) {
        if (seen[i] == 0) {
            return failServer("burst_put_missing");
        }
    }
    return true;
}

static bool sendBurstGet(i64 fd) {
    for (int i = 0; i < kBurstCount; ++i) {
        char request[kRequestCapacity];
        i64 length = 0;
        const bool built =
            appendNumber(request, length, kRequestCapacity, 200 + i) &&
            appendChars(request, length, kRequestCapacity, " GET burst") &&
            appendNumber(request, length, kRequestCapacity, i);
        if (!built || !sendLine(fd, request, length)) {
            return false;
        }
    }
    return true;
}

static bool checkBurstGetResponses(i64 fd) {
    char seen[kBurstCount];
    for (int i = 0; i < kBurstCount; ++i) {
        seen[i] = 0;
    }
    for (int round = 0; round < kBurstCount; ++round) {
        char response[kResponseCapacity];
        if (!readLine(fd, response, kResponseCapacity)) {
            return failServer("burst_get_read");
        }
        i64 id = 0;
        i64 index = 0;
        if (!parseLeadingNumber(response, id, index)) {
            return failServer("burst_get_id");
        }
        if (id < 200 || id >= 200 + kBurstCount) {
            return failServer("burst_get_id");
        }
        const i64 item = id - 200;
        const int slot = static_cast<int>(item);
        if (seen[slot] != 0) {
            return failServer("burst_get_duplicate");
        }
        char expected[128];
        i64 expectedLength = 0;
        const bool built =
            appendChars(expected, expectedLength, 128, " OK value") &&
            appendNumber(expected, expectedLength, 128, item) &&
            appendChars(expected, expectedLength, 128, "-longer-than-sso");
        if (!built) {
            return failServer("burst_get_response");
        }
        if (!textEquals(response + index, expected)) {
            return failServer("burst_get_response");
        }
        seen[slot] = 1;
    }
    for (int i = 0; i < kBurstCount; ++i) {
        if (seen[i] == 0) {
            return failServer("burst_get_missing");
        }
    }
    return true;
}

static bool sendBurstDel(i64 fd) {
    for (int i = 0; i < kBurstCount; ++i) {
        char request[kRequestCapacity];
        i64 length = 0;
        const bool built =
            appendNumber(request, length, kRequestCapacity, 300 + i) &&
            appendChars(request, length, kRequestCapacity, " DEL burst") &&
            appendNumber(request, length, kRequestCapacity, i);
        if (!built || !sendLine(fd, request, length)) {
            return false;
        }
    }
    return true;
}

static bool checkBurstDelResponses(i64 fd) {
    char seen[kBurstCount];
    for (int i = 0; i < kBurstCount; ++i) {
        seen[i] = 0;
    }
    for (int round = 0; round < kBurstCount; ++round) {
        char response[kResponseCapacity];
        if (!readLine(fd, response, kResponseCapacity)) {
            return failServer("burst_del_read");
        }
        i64 id = 0;
        i64 index = 0;
        if (!parseLeadingNumber(response, id, index)) {
            return failServer("burst_del_id");
        }
        if (id < 300 || id >= 300 + kBurstCount) {
            return failServer("burst_del_id");
        }
        const int slot = static_cast<int>(id - 300);
        if (seen[slot] != 0) {
            return failServer("burst_del_duplicate");
        }
        if (!textEquals(response + index, " OK 1")) {
            return failServer("burst_del_response");
        }
        seen[slot] = 1;
    }
    for (int i = 0; i < kBurstCount; ++i) {
        if (seen[i] == 0) {
            return failServer("burst_del_missing");
        }
    }
    return true;
}

static bool testServerProtocol(i64 fd) {
    if (!checkPing(fd)) {
        return false;
    }
    if (!checkExactLine(fd, "2 PUT alpha value-alpha-longer-than-15", "2 OK",
                        "put")) {
        return false;
    }
    if (!checkExactLine(fd, "3 GET alpha", "3 OK value-alpha-longer-than-15",
                        "get")) {
        return false;
    }
    if (!checkExactLine(fd, "4 KEYS", "4 OK 1 alpha", "keys")) {
        return false;
    }
    if (!checkStats(fd)) {
        return false;
    }
    if (!checkExactLine(fd, "6 DEL alpha", "6 OK 1", "del")) {
        return false;
    }
    if (!checkExactLine(fd, "7 GET alpha", "7 ERR not_found",
                        "get_missing")) {
        return false;
    }
    if (!sendBurstPut(fd)) {
        return failServer("burst_put_write");
    }
    if (!checkBurstPutResponses(fd)) {
        return false;
    }
    if (!sendBurstGet(fd)) {
        return failServer("burst_get_write");
    }
    if (!checkBurstGetResponses(fd)) {
        return false;
    }
    if (!sendBurstDel(fd)) {
        return failServer("burst_del_write");
    }
    if (!checkBurstDelResponses(fd)) {
        return false;
    }
    return true;
}

[[noreturn]] static void exitChild(i64 code) {
    (void)sysCall1(kSysExitGroup, code);
    for (;;) {
        __asm__ volatile("pause");
    }
}

static bool testSmallRead() {
    const i64 fd =
        sysCall3(kSysOpen, reinterpret_cast<i64>("/dev/ftl_server"),
                 kOpenReadWrite, 0);
    if (fd < 0) {
        return failServer("small_read");
    }
    char request[kRequestCapacity];
    i64 length = 0;
    const bool sent =
        appendChars(request, length, kRequestCapacity, "8 PING") &&
        sendLine(fd, request, length);
    if (!sent) {
        (void)sysCall1(kSysClose, fd);
        return failServer("small_read");
    }
    char oneByte[1];
    const i64 smallResult =
        sysCall3(kSysRead, fd, reinterpret_cast<i64>(oneByte), 1);
    if (smallResult != -90) {
        (void)sysCall1(kSysClose, fd);
        return failServer("small_read");
    }
    char response[kResponseCapacity];
    const bool received = readLine(fd, response, kResponseCapacity);
    (void)sysCall1(kSysClose, fd);
    if (!received || !textEquals(response, "8 OK pong")) {
        return failServer("small_read");
    }
    return true;
}

static bool containsCommaEllipsis(const char* text) {
    for (i64 index = 0; text[index] != '\0'; ++index) {
        if (text[index] == ',' && text[index + 1] == '.' &&
            text[index + 2] == '.' && text[index + 3] == '.') {
            return true;
        }
    }
    return false;
}

static bool testKeysTruncation() {
    const i64 fd =
        sysCall3(kSysOpen, reinterpret_cast<i64>("/dev/ftl_server"),
                 kOpenReadWrite, 0);
    if (fd < 0) {
        return failServer("keys_trunc");
    }
    bool ok = true;
    char key[64];
    for (int i = 0; i < 9 && ok; ++i) {
        for (int j = 0; j < 62; ++j) {
            key[j] = (j == 0) ? static_cast<char>('a' + i) : 'k';
        }
        key[62] = '\0';
        char request[kRequestCapacity];
        i64 length = 0;
        const bool built =
            appendNumber(request, length, kRequestCapacity, 400 + i) &&
            appendChars(request, length, kRequestCapacity, " PUT ") &&
            appendChars(request, length, kRequestCapacity, key) &&
            appendChars(request, length, kRequestCapacity, " v");
        if (!built || !sendLine(fd, request, length)) {
            ok = false;
            break;
        }
        char response[kResponseCapacity];
        if (!readLine(fd, response, kResponseCapacity)) {
            ok = false;
            break;
        }
        char expected[64];
        i64 expectedLength = 0;
        const bool expectedBuilt =
            appendNumber(expected, expectedLength, 64, 400 + i) &&
            appendChars(expected, expectedLength, 64, " OK");
        if (!expectedBuilt || !textEquals(response, expected)) {
            ok = false;
            break;
        }
    }
    if (ok) {
        char response[kResponseCapacity];
        if (!requestLine(fd, "450 KEYS", response, kResponseCapacity)) {
            ok = false;
        } else if (!textStartsWith(response, "450 OK 9") ||
                   !textContains(response, "...") ||
                   containsCommaEllipsis(response) ||
                   textLength(response) > 512) {
            ok = false;
        }
    }
    (void)sysCall1(kSysClose, fd);
    if (!ok) {
        return failServer("keys_trunc");
    }
    return true;
}

static bool testNonBlockingRead() {
    const i64 fd =
        sysCall3(kSysOpen, reinterpret_cast<i64>("/dev/ftl_server"),
                 kOpenReadWriteNonBlock, 0);
    if (fd < 0) {
        return failServer("nonblock");
    }
    char buffer[kRequestCapacity];
    const i64 result =
        sysCall3(kSysRead, fd, reinterpret_cast<i64>(buffer), sizeof(buffer));
    (void)sysCall1(kSysClose, fd);
    if (result != -kErrorAgain) {
        return failServer("nonblock");
    }
    return true;
}

static bool testNonRootPermission() {
    const i64 pid = sysCall0(kSysFork);
    if (pid < 0) {
        return failServer("perm");
    }
    if (pid == 0) {
        (void)sysCall1(kSysSetUid, kUnprivilegedUid);
        const i64 fd =
            sysCall3(kSysOpen, reinterpret_cast<i64>("/dev/ftl_server"),
                     kOpenReadWrite, 0);
        exitChild(fd >= 0 ? 2 : 0);
    }
    i64 status = 0;
    const i64 waited =
        sysCall4(kSysWait4, pid, reinterpret_cast<i64>(&status), 0, 0);
    if (waited != pid || (status & 0x7f) != 0 ||
        ((status >> 8) & 0xff) != 0) {
        return failServer("perm");
    }
    return true;
}

static bool testBlockingReadInterrupt() {
    int pipeFds[2] = {-1, -1};
    if (sysCall1(kSysPipe, reinterpret_cast<i64>(pipeFds)) != 0) {
        return failServer("signal_read");
    }
    const i64 pid = sysCall0(kSysFork);
    if (pid < 0) {
        (void)sysCall1(kSysClose, pipeFds[0]);
        (void)sysCall1(kSysClose, pipeFds[1]);
        return failServer("signal_read");
    }
    if (pid == 0) {
        (void)sysCall1(kSysClose, pipeFds[0]);
        const i64 fd =
            sysCall3(kSysOpen, reinterpret_cast<i64>("/dev/ftl_server"),
                     kOpenReadWrite, 0);
        if (fd < 0) {
            (void)sysCall1(kSysClose, pipeFds[1]);
            exitChild(4);
        }
        const char ready = 'R';
        (void)sysCall3(kSysWrite, pipeFds[1],
                       reinterpret_cast<i64>(&ready), 1);
        (void)sysCall1(kSysClose, pipeFds[1]);
        char buffer[kRequestCapacity];
        const i64 result =
            sysCall3(kSysRead, fd, reinterpret_cast<i64>(buffer), sizeof(buffer));
        (void)result;
        exitChild(5);
    }
    (void)sysCall1(kSysClose, pipeFds[1]);
    char ready = 0;
    const i64 readyBytes =
        sysCall3(kSysRead, pipeFds[0], reinterpret_cast<i64>(&ready), 1);
    (void)sysCall1(kSysClose, pipeFds[0]);
    i64 status = 0;
    if (readyBytes != 1 || ready != 'R') {
        (void)sysCall2(kSysKill, pid, kSignalKill);
        (void)sysCall4(kSysWait4, pid, reinterpret_cast<i64>(&status), 0, 0);
        return failServer("signal_read");
    }
    kernelTimespec delay{0, 50000000};
    (void)sysCall2(kSysNanosleep, reinterpret_cast<i64>(&delay), 0);
    (void)sysCall2(kSysKill, pid, kSignalKill);
    const i64 waited =
        sysCall4(kSysWait4, pid, reinterpret_cast<i64>(&status), 0, 0);
    if (waited != pid || (status & 0x7f) == 0 || (status & 0x7f) == 0x7f ||
        (status & 0x7f) != kSignalKill) {
        return failServer("signal_read");
    }
    return true;
}

static bool runServerTest() {
    (void)sysCall5(kSysMount, reinterpret_cast<i64>("devtmpfs"),
                   reinterpret_cast<i64>("/dev"),
                   reinterpret_cast<i64>("devtmpfs"), 0,
                   reinterpret_cast<i64>(""));

    const i64 moduleFd =
        sysCall3(kSysOpen, reinterpret_cast<i64>("/ftl_kernel_server.ko"),
                 kOpenReadOnly, 0);
    i64 load = -1;
    if (moduleFd >= 0) {
        load = sysCall3(kSysFinitModule, moduleFd,
                        reinterpret_cast<i64>(""), 0);
        (void)sysCall1(kSysClose, moduleFd);
    }
    if (load != 0) {
        putText("FTL_SERVER_QEMU_FAIL load=");
        putNumber(load);
        putText("\n");
        return false;
    }

    i64 deviceFd = -1;
    for (int attempt = 0; attempt < 256; ++attempt) {
        deviceFd =
            sysCall3(kSysOpen, reinterpret_cast<i64>("/dev/ftl_server"),
                     kOpenReadWrite, 0);
        if (deviceFd >= 0) {
            break;
        }
    }

    bool ok = true;
    if (deviceFd < 0) {
        putText("FTL_SERVER_QEMU_FAIL open=");
        putNumber(deviceFd);
        putText("\n");
        ok = false;
    } else {
        ok = testServerProtocol(deviceFd);
        (void)sysCall1(kSysClose, deviceFd);
    }
    if (ok) {
        ok = testSmallRead();
    }
    if (ok) {
        ok = testKeysTruncation();
    }
    if (ok) {
        ok = testNonBlockingRead();
    }
    if (ok) {
        ok = testNonRootPermission();
    }
    if (ok) {
        ok = testBlockingReadInterrupt();
    }

    const i64 unload =
        sysCall2(kSysDeleteModule, reinterpret_cast<i64>("ftl_kernel_server"),
                 kDeleteNonBlock);
    if (unload != 0) {
        putText("FTL_SERVER_QEMU_FAIL unload=");
        putNumber(unload);
        putText("\n");
        ok = false;
    }
    if (ok) {
        putText("FTL_SERVER_QEMU_OK\n");
    }
    return ok;
}

extern "C" void _start() {
    const i64 fd = sysCall3(kSysOpen,
                            reinterpret_cast<i64>("/ftl_kernel_demo.ko"),
                            kOpenReadOnly, 0);
    putText("FTL_KERNEL_QEMU: open=");
    putNumber(fd);
    putText("\n");

    i64 load = -1;
    if (fd >= 0) {
        load = sysCall3(kSysFinitModule, fd, reinterpret_cast<i64>(""), 0);
        (void)sysCall1(kSysClose, fd);
    }
    putText("FTL_KERNEL_QEMU: load=");
    putNumber(load);
    putText("\n");

    i64 unload = -1;
    if (load == 0) {
        unload = sysCall2(kSysDeleteModule,
                          reinterpret_cast<i64>("ftl_kernel_demo"),
                          kDeleteNonBlock);
    }
    putText("FTL_KERNEL_QEMU: unload=");
    putNumber(unload);
    putText("\n");

    if (load == 0 && unload == 0) {
        putText("FTL_KERNEL_QEMU_OK\n");
        (void)runServerTest();
    } else {
        putText("FTL_KERNEL_QEMU_FAIL\n");
    }

    (void)sysCall4(kSysReboot, 0xfee1dead, 672274793, 0x4321fedc, 0);
    for (;;) {
        __asm__ volatile("pause");
    }
}
