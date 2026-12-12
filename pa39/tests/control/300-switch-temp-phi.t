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
function @dispatch_narrow(%selector : i8, %key : i64) -> i64 {
  block ^entry:
    switch %selector, ^miss, %key:^hit
  block ^hit:
    return i64 1
  block ^miss:
    return i64 0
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
    %narrow = call i64 @dispatch_narrow(-1, 255)
    %d = cmp ne i64 %narrow, 1
    %abcd = binary or i1 %abc, %d
    %exit = convert zext i32 i1 %abcd
    return i32 %exit
}
