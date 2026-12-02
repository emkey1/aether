use "cycle_left";
mod CycleRight {
    export fn right(n: Int) -> Int { if n <= 0 { ret 0; } ret CycleLeft.left(n - 1) + 10; }
}
