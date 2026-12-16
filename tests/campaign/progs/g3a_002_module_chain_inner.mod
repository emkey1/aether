mod Inner {
    export const Unit: Int = 7;

    export fn inc(x: Int) -> Int {
        ret x + Unit;
    }
}
