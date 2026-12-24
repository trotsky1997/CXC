// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    auto first=std::async(std::launch::deferred,[](int n){return n+1;},20);
    if(first.wait_for(std::chrono::milliseconds(0))!=std::future_status::deferred)return 1;
    if(first.get()!=21)return 2;
    auto native=std::async(std::launch::async,[]{return std::expected<int,std::string_view>(42);}).share();
    auto copy=native;
    if(!native.get() || *copy.get()!=42)return 3;
    std::launch policies=std::launch::async|std::launch::deferred;
    auto selected=std::async(policies,[]{return 7;});
    if(selected.get()!=7)return 4;
    auto invalid=cx::future::try_async(static_cast<std::launch>(0),[]{return 1;});
    if(invalid || invalid.error()!=cx::future::launch_errc::invalid_policy)return 5;
    auto ordinary=std::async([]{return 11;});
    if(ordinary.get()!=11)return 6;
    return 0;
}
