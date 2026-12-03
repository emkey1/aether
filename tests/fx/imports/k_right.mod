use "k_left";
mod k_right {
    const K: Text = "z";
    const D: Int = 7;
    export const U: Int = 2;
    export fn right(x: Text) -> Text { ret x + K; }
    export fn right_twice() -> Int { ret D * 2; }
    export fn right_unit() -> Int { ret U; }
    export fn both(x: Int) -> Text { ret int_to_text(left(x)) + K; }
}
