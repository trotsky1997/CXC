// P4466R2
namespace storage { int value; }
namespace facade { using storage::value; }
constexpr auto alias = ^^facade::value;
