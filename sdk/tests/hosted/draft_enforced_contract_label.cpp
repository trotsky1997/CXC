// P4451R2
#include <contracts>
int checks;
bool count(int value){++checks;return value==42;}
int answer(int x)
    pre<std::contracts::controls::enforced>(count(x))
    post<std::contracts::controls::enforced>(result: count(result))
{
    contract_assert<std::contracts::controls::enforced>(count(x));
    return x;
}
int main(){return answer(42)!=42 || checks!=3;}
