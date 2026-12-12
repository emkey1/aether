

## Writing `par`, files, methods, contracts and JSON defaults

Where a task splits its work into independent parts, keeps files, gives records their own operations, states
conditions on a function, or reads a JSON document with defaults, use the form shown here. Every example runs on
the 1.2 build and prints what its comment says.

- **`par` runs your own functions at the same time.** Inside `par { }` write **direct calls only**: no `let`, no
  assignment, no loop, no `fx` (PAR-002). Give each branch **its own record** to write its result into, and never pass
  the same record or array to two branches, even to read (PAR-001). Combine the results after the block.
- **Files.** `write_file(path, text)`, `append_file(path, text)`, `read_file(path)`, `read_lines(path)`,
  `file_exists(path)`, `rename_file(from, to)` and `delete_file(path)`, all inside `fx { }`. The last three return a
  `Bool`. There is no `rename`, `create_file`, `file_size` or `open`.
- **Methods live inside the `type`**, with an implicit `self`. Never give a method a `self` parameter.
- **Contracts.** `@pure`, `@pre` and `@post` each take a line of their own directly above the `fn` (ANN-001). Join
  clauses with `&&`. `@post` may name `result`. For an array parameter, constrain a property: `@pre length(xs) > 0`.
- **JSON with defaults.** `toon_parse(text)` gives a `ToonDoc` and `toon_root(doc)` its root node. Read with
  `toon_get_text_or` / `toon_get_int_or` / `toon_get_real_or` / `toon_get_bool_or (node, "key.path", fallback)`,
  and take a missing list or object with `toon_key_or(node, "key", toon_null())`, whose `toon_len` is 0. There is no
  `json_parse` or `json_key`.

```aether
// prints: north 28 over 3 / south 19 over 2 / all 47
type Part {
    total: Int = 0;
    count: Int = 0;
}

fn summarize(p: Part, xs: Int[]) -> Void {
    loop i in 0..length(xs) {
        p.total = p.total + xs[i];
        p.count = p.count + 1;
    }
    ret;
}

fn main() -> Void {
    let north: Int[] = [12, 7, 9];
    let south: Int[] = [4, 15];
    let a: Part = new Part();
    let b: Part = new Part();
    par {
        summarize(a, north);
        summarize(b, south);
    }
    fx {
        println("north ", a.total, " over ", a.count);
        println("south ", b.total, " over ", b.count);
        println("all ", a.total + b.total);
    }
    ret;
}
```

```aether
// prints: lines 3 total 28 / renamed true; old exists true; new exists false / deleted true
fn main() -> Void {
    let path: Text = "visits.log";
    fx {
        write_file(path, "mon 12\n");
        append_file(path, "tue 7\n");
        append_file(path, "wed 9\n");
    }
    let lines: Text[];
    fx { lines = read_lines(path); }
    let total: Int = 0;
    loop i in 0..length(lines) {
        let parts: Text[] = split(lines[i], " ");
        total = total + parse_int(parts[1]);
    }
    let moved: Bool;
    fx { moved = rename_file(path, "visits.old"); }
    fx {
        println("lines ", length(lines), " total ", total);
        println("renamed ", moved, "; old exists ", file_exists("visits.old"), "; new exists ", file_exists(path));
        println("deleted ", delete_file("visits.old"));
    }
    ret;
}
```

```aether
// prints: Ada -15 overdrawn
type Account {
    name: Text = "";
    balance: Int = 0;

    fn deposit(amount: Int) -> Void {
        self.balance = self.balance + amount;
        ret;
    }

    fn status() -> Text {
        if self.balance < 0 {
            ret "overdrawn";
        }
        ret "ok";
    }
}

fn main() -> Void {
    let a: Account = new Account();
    a.name = "Ada";
    a.deposit(40);
    a.deposit(-55);
    fx { println(a.name, " ", a.balance, " ", a.status()); }
    ret;
}
```

```aether
// prints: 88 -> band 3 / 41 -> band 1 / 100 -> band 4 / 67 -> band 2 / best 100
@pure
@pre score >= 0 && score <= 100
@post result >= 0 && result <= 4
fn band(score: Int) -> Int {
    ret score div 25;
}

@pure
@pre length(xs) > 0
@post result >= xs[0]
fn largest(xs: Int[]) -> Int {
    let best: Int = xs[0];
    loop i in 1..length(xs) {
        if xs[i] > best {
            best = xs[i];
        }
    }
    ret best;
}

fn main() -> Void {
    let scores: Int[] = [88, 41, 100, 67];
    loop i in 0..length(scores) {
        fx { println(scores[i], " -> band ", band(scores[i])); }
    }
    fx { println("best ", largest(scores)); }
    ret;
}
```

```aether
// prints: pen 3 red / cup 1 none
fn main() -> Void {
    let doc: ToonDoc = toon_parse("{\"items\": [{\"name\": \"pen\", \"qty\": 3, \"tag\": {\"color\": \"red\"}}, {\"name\": \"cup\"}]}");
    let root: ToonNode = toon_root(doc);
    let items: ToonNode = toon_key_or(root, "items", toon_null());
    loop i in 0..toon_len(items) {
        let it: ToonNode = toon_at(items, i);
        let name: Text = toon_get_text_or(it, "name", "?");
        let qty: Int = toon_get_int_or(it, "qty", 1);
        let color: Text = toon_get_text_or(it, "tag.color", "none");
        fx { println(name, " ", qty, " ", color); }
    }
    ret;
}
```
