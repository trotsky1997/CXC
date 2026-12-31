// SPDX-License-Identifier: Apache-2.0
#include <cx/net.hpp>
#include <cx/ipc/endpoint.hpp>
#include <array>
#include <unistd.h>

using std::chrono::milliseconds;
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    const auto text=cx::TextView::check("127.0.0.1:0");
    if(!text) return 2;
    const auto local=cx::net::Endpoint::parse(*text);
    if(!local) return 3;
    auto listener=cx::net::listen(*local);
    if(!listener) return 4;
    auto bound=listener->local_endpoint();
    if(!bound || bound->port()==0) return 5;
    auto empty=listener->accept_until(std::chrono::steady_clock::now());
    if(empty) return 6;
    auto client=cx::net::connect(*bound);
    if(!client) return 7;
    auto peer=listener->accept();
    if(!peer || !client->set_nodelay(true) || !client->set_write_timeout(milliseconds(500)) ||
       !peer->set_read_timeout(milliseconds(500))) return 8;
    const std::array<std::byte,5> payload{std::byte{1},std::byte{0},std::byte{2},std::byte{255},std::byte{3}};
    std::array<std::byte,5> received{};
    auto sent=client->write_some(payload);
    if(!sent || *sent!=payload.size() || !client->shutdown_write()) return 9;
    auto got=peer->read_some(received);
    if(!got || got->count!=payload.size() || received!=payload) return 10;
    got=peer->read_some(received);
    if(!got || got->count || !peer->close() || !client->close() || !listener->close()) return 11;
    auto first=cx::net::bind_udp(*local);
    auto second=cx::net::bind_udp(*local);
    if(!first || !second || !first->set_write_timeout(milliseconds(500)) ||
       !second->set_read_timeout(milliseconds(500))) return 12;
    auto target=second->local_endpoint();
    if(!target || !first->send_to(payload,*target)) return 13;
    std::array<std::byte,3> prefix{};
    auto packet=second->recv_from(prefix);
    if(!packet || !packet->truncated || !packet->original_length_known ||
       packet->original_length!=payload.size() || packet->count!=3 ||
       prefix[0]!=payload[0] || prefix[1]!=payload[1] || prefix[2]!=payload[2]) return 14;
    auto endpoint=cx::ipc::Endpoint::unix_socket(argv[1]);
    if(!endpoint) return 15;
    auto service=cx::ipc::Listener::listen(*endpoint);
    if(!service) return 16;
    auto local_client=cx::ipc::Connection::connect(*endpoint);
    if(!local_client) return 17;
    auto local_peer=service->accept_for(milliseconds(500));
    if(!local_peer) return 18;
    auto identity=local_peer->peer();
    if(!identity || !identity->process_id || *identity->process_id!=getpid() ||
       !identity->user_id || *identity->user_id!=geteuid()) return 19;
    auto local_sent=local_client->write_some_for(payload,milliseconds(500));
    received.fill(std::byte{0});
    if(!local_sent || *local_sent!=payload.size()) return 20;
    auto count=local_peer->read_some_for(received,milliseconds(500));
    if(!count || *count!=payload.size() || received!=payload) return 21;
    return 42;
}
