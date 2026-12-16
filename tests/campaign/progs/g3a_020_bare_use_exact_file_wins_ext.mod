mod Geo {
    export const Sides: Int = 3;

    export fn area(w: Int, h: Int) -> Int {
        ret w * h / 2;
    }

    export fn which() -> Text {
        ret "dot-aether";
    }
}
