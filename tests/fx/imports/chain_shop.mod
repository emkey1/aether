mod chain_shop {
    export type Engine {
        power: Real;
        fn half() -> Real { ret self.power / 2.0; }
        fn tune(v: Real) -> Void { self.power = v; ret; }
        fn me() -> Engine { ret self; }
    }
    export type Car { e: Engine; fn engine() -> Engine { ret self.e; } }
    export fn mk() -> Car { ret new Car { e: new Engine { power: 2.5 } }; }
}
