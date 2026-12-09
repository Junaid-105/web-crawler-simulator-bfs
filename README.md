# Web Crawler Simulator (BFS) — Project #18

This is a menu-driven C program that simulates a web crawler. Each web page is a vertex of a directed graph and each hyperlink is a directed edge. The crawler uses breadth-first search (BFS) with a queue written from scratch, and it stops at a depth limit chosen by the user.

> Course: Data Structures and Algorithms II (B.Tech CSE). Author: Shaik Mohammad Junaid (AIML - A)

## Features

- The menu repeats until the user picks Exit. Bad input (letters, empty lines, numbers out of range, spaces in a URL, end of input) is rejected without crashing.
- The graph is an adjacency list and the queue is an array-based FIFO. Only `stdio.h`, `stdlib.h`, `string.h` and `time.h` are used.
- The crawl handles cycles, self-links, duplicate pages, duplicate links and unreachable pages.
- 7 automated test cases with expected outputs.
- A `clock()` benchmark for 1,000, 10,000 and 1,00,000 pages.

## Menu

| # | Option |
|---|--------|
| 1 | Add a web page (vertex) |
| 2 | Add a hyperlink between pages (directed edge) |
| 3 | Display the web graph |
| 4 | Load a sample multi-page website (with cycles) |
| 5 | Run a depth-limited BFS crawl from a seed URL |
| 6 | Run automated test cases |
| 7 | Run the timing benchmark |
| 8 | Exit |

## Compile and Run (GCC)

```bash
# Compile
gcc -std=c99 -Wall -Wextra -O2 -o crawler crawler.c

# Run (Linux / macOS)
./crawler

# Run (Windows, MinGW / PowerShell)
gcc -std=c99 -Wall -Wextra -O2 -o crawler.exe crawler.c
.\crawler.exe
```

Quick demo: choose `4` (load sample site) → `3` (display graph) → `5` with seed `site.com/home` and depth `2`.

Optional memory-safety check:

```bash
gcc -std=c99 -g -fsanitize=address,undefined -o crawler_asan crawler.c && ./crawler_asan
```

## How It Works

1. `Graph` = dynamic array of `Page` (URL + linked list of outgoing `Edge`s).
2. `bfsCrawl(g, start, maxDepth, ...)` marks the seed visited, enqueues it, then repeatedly dequeues a page, crawls it, and enqueues every **unvisited** neighbour with `depth + 1`. Pages at `maxDepth` are crawled but their links are not followed.
3. A page is marked visited **when it is enqueued**, so cycles and duplicate links can never put a page in the queue twice → every page is processed at most once.
4. Invalid input (empty graph, start index out of range, negative depth) returns `-1` instead of crashing.

### Sample website (9 pages, 16 links, with cycles)

```
home     -> about, products, blog      about -> home, team        team     -> about
products -> item1, cart                blog  -> post1, home       post1    -> blog
item1    -> products, cart             cart  -> checkout, home    checkout -> home
```

BFS from `home`, depth 2 visits: `home` → `about, products, blog` → `team, item1, cart, post1` (8 of 9 pages; `checkout` is at depth 3).

## Time & Space Complexity (worst case)

V = number of pages, E = number of hyperlinks, deg(u) = outgoing links of page u.

| Operation | Time | Space (extra) | Reason |
|-----------|------|---------------|--------|
| `addPage` | O(V) | O(1) | Linear duplicate check with `findPage`; the insert itself is amortised O(1) (array doubling). |
| `addLink` | O(deg(u)) ≤ O(V) | O(1) | Walks one page's link list to detect duplicates and find the tail; allocates one edge. |
| `displayGraph` | O(V + E) | O(1) | Prints each page and each link exactly once. |
| `bfsCrawl` | **O(V + E)** | **O(V)** | Each page is enqueued once, each link examined once; `visited[]`, `depth[]` and the queue are each size V. |

Whole graph storage: O(V + E).

## Test Cases

Run option **6**. All 7 tests pass.

| # | Scenario | Input | Expected output | Purpose |
|---|----------|-------|-----------------|---------|
| 1 | Normal multi-page crawl | Sample site, start = 0, depth = 10 | `count=9 order=[0,1,2,3,4,5,6,8,7]` | Verifies level-by-level BFS order on a graph with cycles |
| 2 | Empty graph | No pages, start = 0, depth = 3 | `returned -1` | No crash on empty graph |
| 3 | Single isolated page | 1 page, no links, start = 0, depth = 5 | `count=1 order=[0]` | Crawl of a lone vertex |
| 4 | Duplicates + cycle | Pages a,b,c,a(dup); links a>b, a>b(dup), b>c, c>a, a>a | `dupPage=0 pages=3 dupLink=0 links=4 count=3 order=[0,1,2]` | Duplicates rejected; cycle/self-link terminates |
| 5 | Depth-limited stop | Sample site, start = 0, depth = 1 and depth = 0 | `d1: count=4 [0,1,2,3]` and `d0: count=1 [0]` | Depth limit stops the crawl early |
| 6 | Invalid input | start = 99; start = −1; depth = −1 | all three return `-1` | Bounds / negative-depth validation |
| 7 | Disconnected pages (bonus) | a>b, c>d; start = 0, depth = 10 | `count=2 order=[0,1]` | Unreachable pages are never visited |

## Benchmark (option 7)

Graphs have V pages and E ≈ 3V links (a ring so everything is reachable + 2 pseudo-random links per page). Small graphs are crawled many times and averaged because `clock()` is coarse. One sample run (GCC 13, `-O2`, single-core cloud VM):

| Pages (V) | Links (E) | V + E | Avg BFS time (ms) | ns per (V+E) |
|-----------|-----------|-------|-------------------|--------------|
| 1,000 | 3,000 | 4,000 | 0.0049 | 1.23 |
| 10,000 | 30,000 | 40,000 | 0.1854 | 4.63 |
| 1,00,000 | 3,00,000 | 4,00,000 | 5.1753 | 12.94 |

V + E grows exactly 10 times per step, but the measured time grows about 38 times and then 28 times. The number of operations is still proportional to V + E, so the algorithm is O(V + E). The extra growth is most likely caused by CPU cache misses: the small graph fits in cache and the large one with random links does not. I did not measure cache misses directly, so this is an inference. Timings change from run to run and from machine to machine, so run option 7 yourself and use your own numbers.

## Screenshots (add your own)

| Screen | Placeholder |
|--------|-------------|
| Main menu | `![menu](screenshots/01_menu.png)` |
| Sample site loaded + graph displayed | `![graph](screenshots/02_graph.png)` |
| BFS crawl trace (seed `site.com/home`, depth 2) | `![crawl](screenshots/03_crawl.png)` |
| Automated tests (7/7 pass) | `![tests](screenshots/04_tests.png)` |
| Timing benchmark | `![benchmark](screenshots/05_benchmark.png)` |
| Invalid-input handling | `![validation](screenshots/06_validation.png)` |

## Repository Layout

```
.
├── crawler.c                 # complete program
├── README.md                 # this file
├── Project18_Report.pdf      # short project report
└── screenshots/              # your terminal screenshots
```

## License

Educational use — free to use and modify for learning.
