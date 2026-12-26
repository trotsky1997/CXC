export module lane.editor;
struct Secret { int value; };
export extern "C" int answer(Secret value) noexcept { return value.value; }
