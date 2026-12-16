mod Alpha {
    export const AlphaBase: Int = 1;
    const Step: Int = 3;

    fn helper(x: Int) -> Int {
        ret x + Step;
    }

    export fn alphaScore(x: Int) -> Int {
        ret helper(x) * 2 + AlphaBase;
    }
}
