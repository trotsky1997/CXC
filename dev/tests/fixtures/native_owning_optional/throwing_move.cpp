#include <optional>
struct Risk {
    Risk()=default;
    Risk(const Risk&)=default;
    Risk(Risk&&) noexcept(false){}
    Risk& operator=(const Risk&)=default;
    Risk& operator=(Risk&&) noexcept{return *this;}
};
int main(){std::optional<Risk> value;return value?1:42;}
