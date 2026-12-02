mod shapes {
    export const SIDES: Int = 4;

    export fn area(n: Int) -> Int {
        ret n * n;
    }

    export fn show(n: Int) -> Void {
        fx { println(n); }
        ret;
    }
}
