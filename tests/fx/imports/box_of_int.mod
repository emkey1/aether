mod box_of_int {
    export type Box { xs: Int[]; m: Map[Text, Int]; }
    export fn ints() -> Box { ret new Box { xs: [1], m: {"k": 1} }; }
}
