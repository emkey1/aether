mod Geo {
    export const Sides: Int = 4;

    export fn area(w: Int, h: Int) -> Int {
        ret w * h;
    }

    export fn which() -> Text {
        ret "exact";
    }
}
