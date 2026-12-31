// SPDX-License-Identifier: Apache-2.0
#include <netdb.h>
#include <cx/net/resolve.hpp>

int main() {
    addrinfo hints{};
    hints.ai_family=AF_INET;
    hints.ai_socktype=SOCK_STREAM;
    hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    addrinfo* records=nullptr;
    if(getaddrinfo("127.0.0.1","4567",&hints,&records)!=0 || !records) return 1;
    bool match=records->ai_family==AF_INET && records->ai_addrlen==sizeof(sockaddr_in) &&
               records->ai_addr && !records->ai_next;
    if(match) {
        const auto* ip=reinterpret_cast<const sockaddr_in*>(records->ai_addr);
        match=ntohs(ip->sin_port)==4567 && ntohl(ip->sin_addr.s_addr)==INADDR_LOOPBACK;
    }
    freeaddrinfo(records);
    records=nullptr;
    if(!match || getaddrinfo("not-numeric","4567",&hints,&records)!=EAI_NONAME) return 2;
    auto host=cx::TextView::check("127.0.0.1");
    if(!host)return 3;
    cx::net::ResolveOptions options{};
    options.family=cx::net::AddressFamily::ipv4;
    auto found=cx::net::resolve(*host,4567,options);
    if(!found || found->truncated || found->endpoints.size()!=1 ||
       found->endpoints[0].port()!=4567 ||
       found->endpoints[0].address_bytes()[0]!=std::byte{127})return 4;
    options.max_results=0;
    auto limited=cx::net::resolve(*host,4567,options);
    if(!limited || !limited->truncated || !limited->endpoints.empty())return 5;
    return 42;
}
