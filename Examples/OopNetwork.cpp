#include "core/net_facade.hpp"
#include "mt_facade.hpp"
#include "hl.hpp"
#include "hf.hpp"

#include "console.hpp"

namespace {

void countJob(void* context) noexcept {
    auto* counter = static_cast<ftl::Atomic<ftl::Uint32>*>(context);
    (void)counter->fetch_add(1u, ftl::MemoryOrder::Relaxed);
}

} // namespace

int main() {
    ftl::hl::pool workers;
    workers.set.workers(4).queue(512).spin(false);
    if (!workers.start()) {
        ftl::console::println("pool start failed\n");
        return 1;
    }
    ftl::Atomic<ftl::Uint32> completed{0u};
    for (ftl::Uint32 i = 0u; i < 64u; ++i) {
        if (!workers.submit(&countJob, &completed)) {
            ftl::console::println("submit failed\n");
            return 1;
        }
    }
    if (!workers.wait() || completed.Load(ftl::MemoryOrder::Acquire) != 64u) {
        ftl::console::println("pool wait failed\n");
        return 1;
    }
    if (!workers.stop()) {
        ftl::console::println("pool stop failed\n");
        return 1;
    }

    ftl::net::server back;
    back.set.ip("127.0.0.1");
    back.set.port(0);
    back.set.protocol(ftl::net::protocol::tcp);
    back.set.workers(2);
    if (back.start() != ftl::net::status::ok) {
        ftl::console::println("server start failed\n");
        return 1;
    }

    ftl::net::connect home;
    home.set.ip("127.0.0.1");
    home.set.port(back.boundPort());
    home.set.protocol(ftl::net::protocol::tcp);

    ftl::net::server front;
    ftl::net::packet<ftl::int16_t> temp;
    temp = static_cast<ftl::int16_t>(123);
    temp.crypto.enc(ftl::net::sha256);
    if (front.send(home, temp) != ftl::net::status::ok) {
        ftl::console::println("send failed\n");
        return 1;
    }

    ftl::net::packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    if (back.wait(incoming, &from, 2000u) != ftl::net::status::ok) {
        ftl::console::println("wait failed\n");
        return 1;
    }
    if (incoming.value != 123) {
        ftl::console::println("wrong request value\n");
        return 1;
    }

    ftl::net::packet<ftl::int16_t> reply;
    reply = static_cast<ftl::int16_t>(-123);
    if (back.send(from, reply) != ftl::net::status::ok) {
        ftl::console::println("reply failed\n");
        return 1;
    }

    ftl::net::packet<ftl::int16_t> answer;
    if (front.wait(home, answer, 2000u) != ftl::net::status::ok ||
        answer.value != -123) {
        ftl::console::println("response failed\n");
        return 1;
    }
    if (front.check(home, answer)) {
        ftl::console::println("unexpected extra packet\n");
        return 1;
    }

    (void)back.stop();
    (void)front.stop();
    ftl::console::println("OOP network demo PASS\n");
    return 0;
}
