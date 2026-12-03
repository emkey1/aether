mod k_left {
    const K: Int = 100;
    const D: Int = K * 2;
    export const U: Int = 1;
    export type P { n: Int; fn plus() -> Int { ret self.n + K; } }
    export fn left(x: Int) -> Int { ret x + K; }
    export fn left_twice() -> Int { ret D; }
    export fn left_unit() -> Int { ret U; }
    export fn left_list() -> Int { let xs: Int[] = [0; K]; ret length(xs); }
}
