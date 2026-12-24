// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::packaged_task<std::expected<int,std::string_view>(int)> work([](int n)->std::expected<int,std::string_view>{
        if(n<0)return std::unexpected(std::string_view("negative input"));
        return n*2;
    });
    auto result=work.get_future();
    std::thread worker(std::move(work),21);
    auto value=result.get();worker.join();
    if(!value || *value!=42 || work.valid())return 1;
    std::packaged_task<int()> reused([]{return 7;});
    auto old=reused.get_future();reused.reset();
    auto broken=old.try_get();
    if(broken || broken.error()!=std::future_errc::broken_promise)return 2;
    auto next=reused.get_future().share();reused();
    if(next.get()!=7 || !next.valid())return 3;
    std::packaged_task<void()> done([]{});
    auto completion=done.get_future();done();completion.get();
    return 0;
}
