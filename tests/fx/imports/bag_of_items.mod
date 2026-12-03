mod bag_of_items {
    export type Item { v: Int; tags: Text[]; }
    export type Bag { items: Item[]; grid: Int[][]; name: Text; }
    export fn mk() -> Bag {
        let a: Item = new Item { v: 9, tags: ["p", "q"] };
        ret new Bag { items: [a, new Item { v: 2, tags: [] }], grid: [[1, 2], [3]], name: "xyz" };
    }
}
