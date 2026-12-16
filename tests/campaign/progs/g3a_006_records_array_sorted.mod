mod ShopItems {
    export type Item {
        name: Text;
        qty: Int;
        price: Real;

        fn total() -> Real {
            ret real(self.qty) * self.price;
        }
    }

    fn mk(name: Text, qty: Int, price: Real) -> Item {
        ret new Item { name: name, qty: qty, price: price };
    }

    export fn stock() -> Item[] {
        ret [mk("pear", 3, 0.5), mk("apple", 10, 0.25), mk("fig", 0, 2.0), mk("kiwi", 4, 0.5), mk("date", 7, 1.75)];
    }

    export fn none() -> Item[] {
        let out: Item[] = [];
        ret out;
    }

    export fn restock(items: Item[], n: Int) -> Item[] {
        let out: Item[] = [];
        loop it in items {
            out = out + [mk(it.name, it.qty + n, it.price)];
        }
        ret out;
    }

    export fn cheapest(items: Item[]) -> Item {
        let best: Item = items[0];
        loop it in items {
            if it.price < best.price {
                best = it;
            }
        }
        ret best;
    }
}
