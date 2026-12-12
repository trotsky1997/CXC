// An invalid sizeof, alignof or cast operand in a requires-expression
// parameter's array bound is an invalid substitution: the template
// requirement is false.
struct Incomplete;
template<class T> struct Box {};
template<class T> concept SizeIncomplete = requires (int a[sizeof(Incomplete)]) { a; };
template<class T> concept AlignIncomplete = requires (int a[alignof(Incomplete)]) { a; };
template<class T> concept SizeIncompleteArray = requires (int a[sizeof(Incomplete[2])]) { a; };
template<class T> concept SizeReferenceArray = requires (int a[sizeof(int&[1])]) { a; };
template<class T> concept AlignReferenceArray = requires (int a[alignof(int&[1])]) { a; };
template<class T> concept CastReferenceArray = requires (int a[(int)(int&[1])0 + 1]) { a; };
template<class T> concept SizeBoxReferenceArray = requires (int a[sizeof(Box<int&[1]>)]) { a; };
int main()
{
  return SizeIncomplete<int> + AlignIncomplete<int> + SizeIncompleteArray<int> + SizeReferenceArray<int> +
    AlignReferenceArray<int> + CastReferenceArray<int> + SizeBoxReferenceArray<int>;
}
