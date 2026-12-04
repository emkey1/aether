mod real_shop {
    export type Item {
        price: Real;
        prices: Map[Text, Real];
        fn cost() -> Real { ret self.price; }
        fn all() -> Real[] { ret [0.5, 1.5]; }
    }
    export fn mk() -> Item { ret new Item { price: 2.5, prices: {"a": 2.5} }; }
}
