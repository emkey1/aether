mod ConstsBox {
    const K: Int = 100;
    const Tag: Text = "mod";

    export const Side: Int = 6;
    export const Area: Int = Side * Side;
    export const Rate: Real = 0.25;
    export const Label: Text = "box";
    export const On: Bool = true;
    export const Greeting = "héllo";

    export fn modK() -> Int {
        ret K + 1;
    }

    export fn modTag() -> Text {
        ret Tag + "/" + Label;
    }
}
