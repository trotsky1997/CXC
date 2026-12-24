// SPDX-License-Identifier: Apache-2.0
import std;
using namespace std::string_view_literals;
int main(){
    using result=std::expected<int,std::string_view>;
    std::promise<result> producer;
    auto value=producer.get_future();
    std::thread worker([producer=std::move(producer)]()mutable{producer.set_value(result(42));});
    auto answer=value.get();
    worker.join();
    if(!answer || *answer!=42)return 1;
    std::shared_future<int> broken;
    {std::promise<int> abandoned;broken=abandoned.get_future().share();}
    auto failure=broken.try_get();
    if(failure || failure.error()!=std::future_errc::broken_promise)return 2;
    std::promise<void> done;
    auto event=done.get_future();
    done.set_value();
    event.get();
    return 0;
}
