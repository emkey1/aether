mod Inventory {
    export const Restock: Int = 5;

    export type Item {
        name: Text;
        qty: Int = 1;
        tags: Text[] = [];
        fn worth(price: Int) -> Int { ret self.qty * price; }
    }

    export fn makeItem(name: Text, qty: Int) -> Item {
        ret new Item { name: name, qty: qty };
    }

    export fn restock(it: Item) -> Void {
        it.qty = it.qty + Restock;
        it.tags = it.tags + ["restocked"];
    }

    export fn tally(items: Item[]) -> Map[Text, Int] {
        let m: Map[Text, Int] = {};
        loop it in items {
            m[it.name] = get(m, it.name, 0) + it.qty;
        }
        ret m;
    }

    export fn bump(m: Map[Text, Int], k: Text) -> Map[Text, Int] {
        m[k] = get(m, k, 0) + 1;
        ret m;
    }
}
