use "broken_route_geo";
mod broken_route { export type Route { name: Text; stops: Pt[]; named: Map[Text, Pt];
fn length() -> Real { let s: Real = 0.0; let u: Pt[] = self.stops; loop i in 1..length(u) { s = s + u[i - 1].dist(u[i]); } ret s; }
fn nearest(p: Pt) -> Text { let best: Text = ""; let hi: Real = 1000000.0; let u: Map[Text, Pt] = self.named; loop k in sorted(keys(u)) { let d: Real = u[k].dist(p); if d < hi { hi = d; best = k; } } ret best; } } }
