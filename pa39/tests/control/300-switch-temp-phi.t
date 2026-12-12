function @dispatch(%selector : i64, %key : i64) -> i64 {
  block ^entry:
    %alias = copy i64 %key
    switch %selector, ^miss, %alias:^join, 17:^join
  block ^miss:
    jump ^join
  block ^join:
    %result = phi i64 [^entry: 7, ^miss: 3]
    return i64 %result
}
function @main() -> i32 [role=entry, binding=strong, keep_alias=yes] {
  block ^entry:
    %hit = call i64 @dispatch(-4294967295, -4294967295)
    %literal = call i64 @dispatch(17, -4294967295)
    %miss = call i64 @dispatch(1, -4294967295)
    %a = cmp ne i64 %hit, 7
    %b = cmp ne i64 %literal, 7
    %c = cmp ne i64 %miss, 3
    %ab = binary or i1 %a, %b
    %abc = binary or i1 %ab, %c
    %exit = convert zext i32 i1 %abc
    return i32 %exit
}
