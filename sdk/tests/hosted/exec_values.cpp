#include <execution>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <exception>
namespace ex=std::execution;
using std::this_thread::sync_wait;
int main(){
    auto source=ex::just(2,3)|ex::then([](int a,int b){return a*b;});
    auto both=ex::when_all(std::move(source),ex::just(7));
    auto v=sync_wait(std::move(both));
    if (!v || *v!=std::tuple{6,7}) return 1;
    auto err=ex::just_error(6)|ex::upon_error([](int i){return i*7;});
    if (sync_wait(std::move(err)).value()!=std::tuple{42}) return 2;
    auto cancelled=ex::just() | ex::let_value([]{return ex::just_stopped();})
       | ex::upon_stopped([]{return 3;});
    if (sync_wait(std::move(cancelled)).value()!=std::tuple{3}) return 3;
    auto recovered=ex::just_stopped()|ex::upon_stopped([]{return 9;});
    if (sync_wait(std::move(recovered)).value()!=std::tuple{9})return 4;
    try {
        sync_wait(ex::just() | ex::then([]()->int{throw std::runtime_error("err");}));
        return 5;
    }catch(const std::runtime_error&) {}
    auto nested=ex::just(3)|ex::let_value([](int& v){return ex::just(v*14);});
    return sync_wait(std::move(nested)).value()!=std::tuple{42};
}
