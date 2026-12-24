import std;

namespace
{
int failures = 0;

void check(bool condition)
{
    if (!condition)
        ++failures;
}

void test_integer_conversions()
{
    char* end = nullptr;

    const char positive_long[] = "  +123tail";
    check(std::strtol(positive_long, &end, 10) == 123);
    check(end == positive_long + 6 && *end == 't');

    const char negative_long[] = "-42!";
    check(std::strtol(negative_long, &end, 10) == -42);
    check(end == negative_long + 3 && *end == '!');

    const char long_max_text[] = "9223372036854775807x";
    const long long_max_as_long = std::numeric_limits<long>::max();
    // Use the decimal representation appropriate to the implementation's long width.
    const char* long_endpoint = nullptr;
    const long parsed_long_max = std::strtol(long_max_text, const_cast<char**>(&long_endpoint), 10);
    check(parsed_long_max == long_max_as_long);
    check(long_endpoint != long_max_text);

    const char unsigned_text[] = "18446744073709551615;";
    check(std::strtoul(unsigned_text, &end, 10) == std::numeric_limits<unsigned long>::max());
    check(end == unsigned_text + 20 && *end == ';');

    const char unsigned_negative[] = "-1!";
    check(std::strtoul(unsigned_negative, &end, 10) == std::numeric_limits<unsigned long>::max());
    check(end == unsigned_negative + 2 && *end == '!');

    const char long_long_text[] = "9223372036854775807,";
    check(std::strtoll(long_long_text, &end, 10) == std::numeric_limits<long long>::max());
    check(end == long_long_text + 19 && *end == ',');

    const char unsigned_long_long_text[] = "18446744073709551615,";
    check(std::strtoull(unsigned_long_long_text, &end, 10) == std::numeric_limits<unsigned long long>::max());
    check(end == unsigned_long_long_text + 20 && *end == ',');

    const char base_auto[] = "0x2a!";
    check(std::strtol(base_auto, &end, 0) == 42);
    check(end == base_auto + 4 && *end == '!');

    const char no_digits[] = "  +x";
    check(std::strtol(no_digits, &end, 10) == 0);
    check(end == no_digits);

    check(std::atoi("-17") == -17);
    check(std::atol("+29") == 29);
    check(std::atoll("  314 ") == 314);
}

void test_character_classification()
{
    const int upper_a = static_cast<unsigned char>('A');
    const int lower_z = static_cast<unsigned char>('z');
    const int digit_7 = static_cast<unsigned char>('7');
    const int space = static_cast<unsigned char>(' ');
    const int tab = static_cast<unsigned char>('\\t');
    const int punctuation = static_cast<unsigned char>('!');
    const int control = static_cast<unsigned char>('\\n');

    check(std::isalnum(upper_a) != 0 && std::isalpha(upper_a) != 0);
    check(std::isupper(upper_a) != 0 && std::islower(upper_a) == 0);
    check(std::isalnum(lower_z) != 0 && std::islower(lower_z) != 0);
    check(std::isdigit(digit_7) != 0 && std::isxdigit(digit_7) != 0);
    check(std::isblank(space) != 0 && std::isspace(space) != 0);
    check(std::isblank(tab) != 0 && std::iscntrl(tab) != 0);
    check(std::isgraph(punctuation) != 0 && std::ispunct(punctuation) != 0);
    check(std::isprint(space) != 0 && std::isgraph(space) == 0);
    check(std::iscntrl(control) != 0 && std::isprint(control) == 0);
    check(std::tolower(upper_a) == static_cast<unsigned char>('a'));
    check(std::toupper(lower_z) == static_cast<unsigned char>('Z'));

    // EOF is -1 in the C character API; all ctype calls accept it safely.
    check(std::isalnum(-1) == 0 && std::isalpha(-1) == 0 && std::isblank(-1) == 0);
    check(std::iscntrl(-1) == 0 && std::isdigit(-1) == 0 && std::isgraph(-1) == 0);
    check(std::islower(-1) == 0 && std::isprint(-1) == 0 && std::ispunct(-1) == 0);
    check(std::isspace(-1) == 0 && std::isupper(-1) == 0 && std::isxdigit(-1) == 0);
    check(std::tolower(-1) == -1 && std::toupper(-1) == -1);
}
}

int main()
{
    test_integer_conversions();
    test_character_classification();
    return failures == 0 ? 0 : 1;
}
