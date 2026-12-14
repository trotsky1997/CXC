# Moving a load to a pointer phi's predecessor must use that edge's address.
# After the mutating call and a 24-byte step, the endpoints contain 17 and 41.
# The reverse walk checks the same translation with a negative stride.
global @points : obj<56x8> = { i64 0 i64 0 i64 0 i64 0 i64 0 i64 0 i64 0 }

function @mutate(%p : ptr) -> void [no_inline=yes] {
  block ^entry:
    %a = index i8 %p, 24
    %b = index i8 %p, 48
    store i32 17, %a
    store i32 41, %b
    return void
}

function @walk(%base : ptr) -> i32 [no_inline=yes] {
  block ^entry:
    %first = load i32 %base
    %end = index i8 %base, 24
    %last = load i32 %end
    jump ^loop

  block ^loop:
    %p = phi ptr [^entry: %base, ^latch: %next]
    %i = phi i32 [^entry: 0, ^latch: 1]
    %next = index i8 %p, 24
    %right = load i32 %next
    %left = load i32 %p
    %diff = binary sub i32 %right, %left
    %done = cmp eq i32 %i, 1
    branch %done, ^exit, ^latch

  block ^latch:
    call void @mutate(%p)
    jump ^loop

  block ^exit:
    return i32 %diff
}

function @mutate_back(%p : ptr) -> void [no_inline=yes] {
  block ^entry:
    %a = index i8 %p, -24
    %b = index i8 %p, -48
    store i32 17, %a
    store i32 41, %b
    return void
}

function @walk_back(%base : ptr) -> i32 [no_inline=yes] {
  block ^entry:
    %first = load i32 %base
    %end = index i8 %base, -24
    %last = load i32 %end
    jump ^loop

  block ^loop:
    %p = phi ptr [^entry: %base, ^latch: %next]
    %i = phi i32 [^entry: 0, ^latch: 1]
    %next = index i8 %p, -24
    %right = load i32 %next
    %left = load i32 %p
    %diff = binary sub i32 %right, %left
    %done = cmp eq i32 %i, 1
    branch %done, ^exit, ^latch

  block ^latch:
    call void @mutate_back(%p)
    jump ^loop

  block ^exit:
    return i32 %diff
}

function @main() -> i32 [role=entry] {
  block ^entry:
    %answer = call i32 @walk(@points)
    %bad_forward = cmp ne i32 %answer, 24
    %back = index i8 @points, 48
    %answer_back = call i32 @walk_back(%back)
    %bad_back = cmp ne i32 %answer_back, 24
    %bad = binary or i1 %bad_forward, %bad_back
    %result = convert zext i32 i1 %bad
    return i32 %result
}
