mod box_of_real {
    export type Box { xs: Real[]; m: Map[Text, Real]; }
    export fn reals() -> Box { ret new Box { xs: [2.5], m: {"k": 2.5} }; }
}
