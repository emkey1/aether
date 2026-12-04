mod shelf_of_maps {
    export type Tag { w: Real; n: Int; fn half() -> Real { ret self.w / 2.0; } }
    export type Shelf {
        stock: Map[Text, Int];
        prices: Map[Text, Real];
        rows: Map[Text, Int[]];
        tags: Map[Text, Tag];
        fn names() -> Text[] { ret sorted(keys(self.stock)); }
        fn costs() -> Real[] { ret values(self.prices); }
        fn first(sep: Text) -> Text { ret self.names()[0] + sep; }
        fn count() -> Int { ret length(self.stock); }
    }
    export fn mk() -> Shelf {
        let t: Tag = new Tag { w: 2.5, n: 3 };
        ret new Shelf { stock: {"b": 2, "a": 1}, prices: {"a": 2.5, "b": 0.5},
                        rows: {"x": [1, 2], "y": [3]}, tags: {"t": t} };
    }
}
