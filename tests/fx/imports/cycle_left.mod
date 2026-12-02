use "cycle_right";
mod CycleLeft {
    export fn left(n: Int) -> Int { if n <= 0 { ret 0; } ret CycleRight.right(n - 1) + 1; }
}
