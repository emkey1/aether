mod Tally {
    export const Unknown: Text = "?";

    export type Bucket {
        label: Text;
        counts: Map[Text, Int];
        seen: Int = 0;

        fn add(w: Text) -> Void {
            let k: Text = if length(w) == 0 { Unknown } else { lower(w) };
            self.counts[k] = get(self.counts, k, 0) + 1;
            self.seen = self.seen + 1;
        }

        @post result >= 0
        fn countOf(w: Text) -> Int {
            ret get(self.counts, lower(w), 0);
        }

        fn top() -> Text {
            let best: Text = "";
            let n: Int = -1;
            loop k in sorted(keys(self.counts)) {
                if self.counts[k] > n {
                    best = k;
                    n = self.counts[k];
                }
            }
            ret best;
        }
    }

    export fn bucket(label: Text) -> Bucket {
        ret new Bucket { label: label };
    }

    export fn fillFrom(b: Bucket, text: Text) -> Void {
        loop w in split(text, " ") { b.add(w); }
    }

    export fn merged(a: Bucket, b: Bucket) -> Map[Text, Int] {
        let m: Map[Text, Int] = a.counts;
        loop k in b.counts { m[k] = get(m, k, 0) + b.counts[k]; }
        ret m;
    }
}
