mod broken_route_geo { export type Pt { x: Real; y: Real;
fn dist(o: Pt) -> Real { let dx: Real = self.x - o.x; let dy: Real = self.y - o.y; ret sqrt(dx * dx + dy * dy); } } }
