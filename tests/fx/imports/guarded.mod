mod guarded {
    @pre(x > 0)
    export fn dbl(x: Int) -> Int { ret x * 2; }
    export fn inner(x: Int) -> Int {
        ret dbl(x);
    }
}
