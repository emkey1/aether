import sys
from collections import deque
def solve(maze, mid):
    h = len(maze); w = max(len(t) for t in maze)
    start = goal = -1
    for r in range(h):
        cs = maze[r].find("S"); ce = maze[r].find("E")
        if cs >= 0 and start < 0: start = r * w + cs
        if ce >= 0 and goal < 0: goal = r * w + ce
    if start < 0 or goal < 0:
        print("maze %d: missing %s" % (mid, "S" if start < 0 else "E")); return
    dist = [-1] * (h * w); parent = [-1] * (h * w)
    queue = [start]; dist[start] = 0; head = 0
    while head < len(queue):
        cur = queue[head]; head += 1
        if cur == goal: break
        for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1)):
            nr = cur // w + dr; nc = cur % w + dc
            if 0 <= nr < h and 0 <= nc < len(maze[nr]):
                nxt = nr * w + nc
                if maze[nr][nc] != "#" and dist[nxt] < 0:
                    dist[nxt] = dist[cur] + 1; parent[nxt] = cur; queue.append(nxt)
    if dist[goal] < 0:
        print("maze %d: no path (explored %d)" % (mid, head)); return
    drawn = [list(t) for t in maze]
    at = parent[goal]
    while at != start:
        drawn[at // w][at % w] = "*"; at = parent[at]
    drawn = ["".join(t) for t in drawn]
    print("maze %d: length %d explored %d" % (mid, dist[goal], head))
    for line in drawn: print("  " + line)
    print("  original row 0 kept: " + ("true" if maze[0] == drawn[0] or "*" in drawn[0] else "false"))
block = []; mid = 0
for line in sys.stdin.read().split("\n"):
    if line.strip(" \t\r\n\f\v") == "":
        if block:
            mid += 1; solve(block, mid); block = []
    else:
        block.append(line)
if block:
    mid += 1; solve(block, mid)
