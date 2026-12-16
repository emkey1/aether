mod WordStats {
    export type Bag {
        items: Text[];
        count: Int;
    }

    export fn counts(words: Text[]) -> Map[Text, Int] {
        let m: Map[Text, Int] = {};
        loop w in words {
            m[w] = get(m, w, 0) + 1;
        }
        ret m;
    }

    export fn byLength(words: Text[]) -> Map[Int, Text[]] {
        let g: Map[Int, Text[]] = {};
        loop w in words {
            let k: Int = length(w);
            if !has(g, k) {
                g[k] = [];
            }
            g[k] = g[k] + [w];
        }
        ret g;
    }

    export fn addTo(b: Bag, w: Text) -> Void {
        b.items = b.items + [w];
        b.count = b.count + 1;
        ret;
    }

    export fn emptyCounts() -> Map[Text, Int] {
        let m: Map[Text, Int] = {};
        ret m;
    }
}
