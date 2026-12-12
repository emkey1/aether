class Player:
    def __init__(self, name):
        self.name = name
        self.total = 0
        self.games = 0
    def addGame(self, points):
        self.total += points
        self.games += 1
    def average(self):
        return 0.0 if self.games == 0 else self.total / self.games
results = [("zed", 12), ("amy", 30), ("bob", 18), ("amy", 9), ("zed", 20), ("cat", 25), ("bob", 14), ("cat", 14), ("dan", 21)]
players = {}
for n, p in results:
    if n not in players:
        players[n] = Player(n)
    players[n].addGame(p)
ranked = sorted(players.values(), key=lambda pl: (-pl.total, pl.name))
for i, pl in enumerate(ranked, 1):
    print(f"{i}. {pl.name} total={pl.total} games={pl.games} avg={pl.average():.1f}")
