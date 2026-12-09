/*
 * crawler.c  -  Project #18: Web Crawler Simulator
 * Course   : Data Structures & Algorithms II (B.Tech CSE)
 * Topic    : Breadth-First Search (BFS) over a directed graph of linked web pages
 *
 * Idea:
 *   - Every web page   = a vertex   (identified by its URL string)
 *   - Every hyperlink  = a directed edge  (page A -> page B)
 *   - A crawler starts at a "seed" page and visits all pages reachable
 *     within a given number of link-hops (depth limit), level by level.
 *
 * Data structures (all written from scratch, no external libraries):
 *   - Graph : adjacency list (array of pages, each with a linked list of links)
 *   - Queue : array-based FIFO queue of ints (used by BFS)
 *
 * Build : gcc -std=c99 -Wall -Wextra -O2 -o crawler crawler.c
 * Run   : ./crawler
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define URL_LEN         64        /* max URL length including '\0'          */
#define INPUT_LEN       128       /* size of the line buffer for input       */
#define MAX_DEPTH_INPUT 1000000   /* largest depth the menu will accept      */

/* ------------------------------------------------------------------ */
/*                         DATA STRUCTURES                            */
/* ------------------------------------------------------------------ */

/* One hyperlink (directed edge) stored in a singly linked list. */
typedef struct Edge {
    int          to;      /* index of the page this link points to */
    struct Edge *next;    /* next link on the same page            */
} Edge;

/* One web page (vertex). */
typedef struct {
    char  url[URL_LEN];   /* page address, e.g. "site.com/home"    */
    Edge *head;           /* list of outgoing hyperlinks           */
} Page;

/* The web graph (adjacency list). */
typedef struct {
    Page *pages;          /* dynamic array of pages (grows by doubling) */
    int   numPages;       /* V : number of pages                        */
    int   capacity;       /* allocated size of pages[]                  */
    int   numLinks;       /* E : number of hyperlinks                   */
} Graph;

/* Simple FIFO queue. Each page is enqueued at most once during a BFS,
 * so a plain (non-circular) array of size V is always big enough. */
typedef struct {
    int *data;
    int  front;           /* index of next item to remove */
    int  rear;            /* index where next item goes   */
    int  capacity;
} Queue;

/* ------------------------------------------------------------------ */
/*                           QUEUE (FIFO)                             */
/* ------------------------------------------------------------------ */

/* Create an empty queue able to hold 'capacity' items. Returns 1 / 0. */
static int queueInit(Queue *q, int capacity) {
    q->data = (int *)malloc((size_t)capacity * sizeof(int));
    q->front = q->rear = 0;
    q->capacity = capacity;
    return q->data != NULL;
}

static int queueIsEmpty(const Queue *q) { return q->front == q->rear; }

/* Add 'value' at the back. Returns 1 on success, 0 if full.  O(1) */
static int enqueue(Queue *q, int value) {
    if (q->rear >= q->capacity) return 0;
    q->data[q->rear++] = value;
    return 1;
}

/* Remove and return the front item. Caller must check not-empty. O(1) */
static int dequeue(Queue *q) { return q->data[q->front++]; }

static void queueFree(Queue *q) { free(q->data); q->data = NULL; }

/* ------------------------------------------------------------------ */
/*                       GRAPH OPERATIONS                             */
/* ------------------------------------------------------------------ */

/* Prepare an empty graph with room for 'cap' pages. Returns 1 / 0. */
static int graphInit(Graph *g, int cap) {
    if (cap < 4) cap = 4;
    g->pages = (Page *)malloc((size_t)cap * sizeof(Page));
    g->numPages = 0;
    g->numLinks = 0;
    g->capacity = g->pages ? cap : 0;
    return g->pages != NULL;
}

/* Free every edge list and the page array, then reset the graph. */
static void graphFree(Graph *g) {
    for (int i = 0; i < g->numPages; i++) {
        Edge *e = g->pages[i].head;
        while (e) { Edge *nx = e->next; free(e); e = nx; }
    }
    free(g->pages);
    g->pages = NULL;
    g->numPages = g->numLinks = g->capacity = 0;
}

/* Linear search for a URL. Returns its index, or -1 if absent.  O(V) */
static int findPage(const Graph *g, const char *url) {
    for (int i = 0; i < g->numPages; i++)
        if (strcmp(g->pages[i].url, url) == 0) return i;
    return -1;
}

/* Double the page array when it is full. Returns 1 / 0. */
static int ensureCapacity(Graph *g) {
    if (g->numPages < g->capacity) return 1;
    int newCap = g->capacity > 0 ? g->capacity * 2 : 4;
    Page *p = (Page *)realloc(g->pages, (size_t)newCap * sizeof(Page));
    if (!p) return 0;
    g->pages = p;
    g->capacity = newCap;
    return 1;
}

/*
 * addPage : insert a new page (vertex).
 * Returns  1  page added
 *          0  page already exists (duplicate ignored)
 *         -1  invalid URL (empty / too long) or out of memory
 * Time O(V) because of the duplicate check; the insertion itself is O(1)
 * amortised.
 */
static int addPage(Graph *g, const char *url) {
    if (url == NULL || url[0] == '\0' || strlen(url) >= URL_LEN) return -1;
    if (findPage(g, url) >= 0) return 0;
    if (!ensureCapacity(g)) return -1;
    strcpy(g->pages[g->numPages].url, url);   /* length already checked */
    g->pages[g->numPages].head = NULL;
    g->numPages++;
    return 1;
}

/*
 * addLink : insert a directed hyperlink from page 'from' to page 'to'.
 * Returns  1  link added
 *          0  link already exists (duplicate ignored)
 *         -1  invalid index or out of memory
 * Time O(deg(from)) : we walk the page's link list once to look for a
 * duplicate and, at the same time, find the tail to append at.
 * Self-links (a page linking to itself) and cycles are allowed.
 */
static int addLink(Graph *g, int from, int to) {
    if (from < 0 || from >= g->numPages || to < 0 || to >= g->numPages)
        return -1;

    Edge **slot = &g->pages[from].head;      /* points at the "next" pointer */
    while (*slot != NULL) {                  /* walk to the end of the list  */
        if ((*slot)->to == to) return 0;     /* duplicate hyperlink          */
        slot = &(*slot)->next;
    }
    Edge *e = (Edge *)malloc(sizeof(Edge));
    if (!e) return -1;
    e->to = to;
    e->next = NULL;
    *slot = e;                               /* append at the tail           */
    g->numLinks++;
    return 1;
}

/* Print the adjacency list of the whole graph.  O(V + E) */
static void displayGraph(const Graph *g) {
    if (g->numPages == 0) { printf("  (the web graph is empty)\n"); return; }
    printf("\n  Web graph: %d page(s), %d hyperlink(s)\n", g->numPages, g->numLinks);
    printf("  ---------------------------------------------\n");
    for (int i = 0; i < g->numPages; i++) {
        printf("  [%d] %s", i, g->pages[i].url);
        Edge *e = g->pages[i].head;
        if (!e) { printf("  -> (no outgoing links)\n"); continue; }
        printf("  ->");
        for (; e; e = e->next) printf(" [%d]%s", e->to, g->pages[e->to].url);
        printf("\n");
    }
}

/* ------------------------------------------------------------------ */
/*              CORE ALGORITHM : DEPTH-LIMITED BFS CRAWL              */
/* ------------------------------------------------------------------ */

/*
 * bfsCrawl : visit every page reachable from 'start' using at most
 *            'maxDepth' link-hops, in breadth-first (level) order.
 *
 *   start    index of the seed page
 *   maxDepth 0 = only the seed page, 1 = seed + pages it links to, ...
 *   order    optional array (size >= numPages) that receives the visit
 *            order; pass NULL if not needed
 *   verbose  1 = print the crawl trace, 0 = silent (tests / benchmark)
 *
 * Returns the number of pages visited, or -1 for invalid input
 * (empty graph, start out of range, negative depth).
 *
 * How it works:
 *   1. Mark the seed visited, give it depth 0, put it in the queue.
 *   2. Repeat: take the front page u from the queue and "crawl" it.
 *   3. If u is already at maxDepth, do not follow its links.
 *   4. Otherwise, for each link u -> v with v not visited yet:
 *        mark v visited (so cycles / duplicates never re-add it),
 *        depth[v] = depth[u] + 1, and enqueue v.
 *   5. Stop when the queue is empty.
 * Because the queue is FIFO, all pages at depth d are crawled before any
 * page at depth d+1  ->  BFS order.
 *
 * Time  O(V + E)  : every page is enqueued once, every link examined once.
 * Space O(V)      : visited[], depth[] and the queue are each size V.
 */
static int bfsCrawl(const Graph *g, int start, int maxDepth, int *order, int verbose) {
    if (g == NULL || start < 0 || start >= g->numPages || maxDepth < 0)
        return -1;

    int   n       = g->numPages;
    char *visited = (char *)calloc((size_t)n, sizeof(char));
    int  *depth   = (int *)malloc((size_t)n * sizeof(int));
    Queue q;
    if (!visited || !depth || !queueInit(&q, n)) {
        free(visited); free(depth);
        return -1;
    }

    int count = 0;
    visited[start] = 1;
    depth[start]   = 0;
    enqueue(&q, start);

    while (!queueIsEmpty(&q)) {
        int u = dequeue(&q);                 /* crawl this page */
        if (order) order[count] = u;
        count++;
        if (verbose)
            printf("  %*sDepth %d : [%d] %s\n", depth[u] * 2, "", depth[u], u, g->pages[u].url);

        if (depth[u] >= maxDepth) continue;  /* depth limit reached */

        for (Edge *e = g->pages[u].head; e != NULL; e = e->next) {
            int v = e->to;
            if (!visited[v]) {
                visited[v] = 1;              /* mark when queued, not when popped */
                depth[v]   = depth[u] + 1;
                enqueue(&q, v);
            }
        }
    }

    queueFree(&q);
    free(visited);
    free(depth);
    return count;
}

/* ------------------------------------------------------------------ */
/*                         SAMPLE WEBSITE                             */
/* ------------------------------------------------------------------ */

/* Builds a 9-page site that contains several cycles
 * (home<->about, home->blog->home, about<->team, blog<->post1, ...).   */
static void loadSampleSite(Graph *g) {
    static const char *names[9] = {
        "site.com/home",     /* 0 */
        "site.com/about",    /* 1 */
        "site.com/products", /* 2 */
        "site.com/blog",     /* 3 */
        "site.com/team",     /* 4 */
        "site.com/item1",    /* 5 */
        "site.com/cart",     /* 6 */
        "site.com/checkout", /* 7 */
        "site.com/post1"     /* 8 */
    };
    static const int links[][2] = {
        {0,1},{0,2},{0,3},   /* home     -> about, products, blog   */
        {1,0},{1,4},         /* about    -> home, team              */
        {2,5},{2,6},         /* products -> item1, cart             */
        {3,8},{3,0},         /* blog     -> post1, home             */
        {4,1},               /* team     -> about                   */
        {5,2},{5,6},         /* item1    -> products, cart          */
        {6,7},{6,0},         /* cart     -> checkout, home          */
        {7,0},               /* checkout -> home                    */
        {8,3}                /* post1    -> blog                    */
    };
    graphFree(g);
    graphInit(g, 16);
    for (int i = 0; i < 9; i++) addPage(g, names[i]);
    for (size_t i = 0; i < sizeof(links) / sizeof(links[0]); i++)
        addLink(g, links[i][0], links[i][1]);
}

/* ------------------------------------------------------------------ */
/*                     AUTOMATED TEST CASES                           */
/* ------------------------------------------------------------------ */

static int testsPassed = 0, testsFailed = 0;

/* Turn a visit order into text such as "count=4 order=[0,1,2,3]". */
static void formatOrder(char *buf, size_t size, int count, const int *order) {
    size_t used = 0;
    int w = snprintf(buf, size, "count=%d order=[", count);
    used = (w > 0) ? (size_t)w : 0;
    for (int i = 0; i < count && used + 12 < size; i++) {
        w = snprintf(buf + used, size - used, "%s%d", i ? "," : "", order[i]);
        used += (w > 0) ? (size_t)w : 0;
    }
    snprintf(buf + used, size - used, "]");
}

static void report(int num, const char *title, const char *input,
                   const char *expected, const char *actual, int pass) {
    printf("\n  Test %d: %s\n", num, title);
    printf("    Input    : %s\n", input);
    printf("    Expected : %s\n", expected);
    printf("    Actual   : %s\n", actual);
    printf("    Result   : %s\n", pass ? "PASS" : "FAIL");
    if (pass) testsPassed++; else testsFailed++;
}

/* Run a crawl and compare with the expected order. */
static int crawlMatches(const Graph *g, int start, int depth,
                        const int *exp, int expN, char *actual, size_t asz) {
    int order[32] = {0};
    int c = bfsCrawl(g, start, depth, order, 0);
    if (c < 0) { snprintf(actual, asz, "returned -1"); return 0; }
    formatOrder(actual, asz, c, order);
    if (c != expN) return 0;
    for (int i = 0; i < expN; i++) if (order[i] != exp[i]) return 0;
    return 1;
}

static void runTests(void) {
    char actual[160];
    Graph g;
    testsPassed = testsFailed = 0;
    printf("\n========== AUTOMATED TEST CASES ==========\n");

    /* ---- Test 1: normal multi-page crawl ---- */
    graphInit(&g, 16);
    loadSampleSite(&g);
    {
        int exp[] = {0,1,2,3,4,5,6,8,7};
        int ok = crawlMatches(&g, 0, 10, exp, 9, actual, sizeof actual);
        report(1, "Normal multi-page crawl (sample site with cycles)",
               "sample site, start=0 (home), depth=10",
               "count=9 order=[0,1,2,3,4,5,6,8,7]", actual, ok);
    }

    /* ---- Test 5: depth-limited crawl stops early (uses same graph) ---- */
    {
        int exp1[] = {0,1,2,3}, exp0[] = {0};
        char a1[80], a0[80], both[200];
        int ok1 = crawlMatches(&g, 0, 1, exp1, 4, a1, sizeof a1);
        int ok0 = crawlMatches(&g, 0, 0, exp0, 1, a0, sizeof a0);
        snprintf(both, sizeof both, "d1: %s | d0: %s", a1, a0);
        report(5, "Depth-limited crawl stops early",
               "sample site, start=0, depth=1 and depth=0",
               "d1: count=4 order=[0,1,2,3] | d0: count=1 order=[0]",
               both, ok1 && ok0);
    }

    /* ---- Test 6: invalid input ---- */
    {
        int r1 = bfsCrawl(&g, 99, 3, NULL, 0);   /* start too large */
        int r2 = bfsCrawl(&g, -1, 3, NULL, 0);   /* start negative  */
        int r3 = bfsCrawl(&g,  0, -1, NULL, 0);  /* depth negative  */
        snprintf(actual, sizeof actual, "start=99 -> %d, start=-1 -> %d, depth=-1 -> %d", r1, r2, r3);
        report(6, "Invalid input: out-of-bounds start index / negative depth",
               "start=99,depth=3 ; start=-1,depth=3 ; start=0,depth=-1",
               "start=99 -> -1, start=-1 -> -1, depth=-1 -> -1",
               actual, r1 == -1 && r2 == -1 && r3 == -1);
    }
    graphFree(&g);

    /* ---- Test 2: empty graph ---- */
    graphInit(&g, 4);
    {
        int r = bfsCrawl(&g, 0, 3, NULL, 0);
        snprintf(actual, sizeof actual, "returned %d", r);
        report(2, "Edge case: empty graph",
               "no pages, start=0, depth=3",
               "returned -1 (nothing to crawl, no crash)", actual, r == -1);
    }

    /* ---- Test 3: single isolated page ---- */
    addPage(&g, "lonely.com");
    {
        int exp[] = {0};
        int ok = crawlMatches(&g, 0, 5, exp, 1, actual, sizeof actual);
        report(3, "Edge case: single isolated page",
               "1 page (no links), start=0, depth=5",
               "count=1 order=[0]", actual, ok);
    }
    graphFree(&g);

    /* ---- Test 4: duplicate pages, duplicate links, cycles, self-link ---- */
    graphInit(&g, 4);
    addPage(&g, "a.com"); addPage(&g, "b.com"); addPage(&g, "c.com");
    {
        int dupPage = addPage(&g, "a.com");        /* expect 0 */
        addLink(&g, 0, 1);
        int dupLink = addLink(&g, 0, 1);           /* expect 0 */
        addLink(&g, 1, 2);
        addLink(&g, 2, 0);                         /* closes the cycle a->b->c->a */
        addLink(&g, 0, 0);                         /* self-link */
        int exp[] = {0,1,2};
        char a2[100];
        int ok = crawlMatches(&g, 0, 10, exp, 3, a2, sizeof a2);
        snprintf(actual, sizeof actual, "dupPage=%d pages=%d dupLink=%d links=%d %s",
                 dupPage, g.numPages, dupLink, g.numLinks, a2);
        ok = ok && dupPage == 0 && g.numPages == 3 && dupLink == 0 && g.numLinks == 4;
        report(4, "Edge case: duplicate pages, duplicate links, cycle + self-link",
               "pages a,b,c,a(dup); links a>b,a>b(dup),b>c,c>a,a>a; crawl from 0",
               "dupPage=0 pages=3 dupLink=0 links=4 count=3 order=[0,1,2]",
               actual, ok);
    }
    graphFree(&g);

    /* ---- Test 7 (bonus): disconnected pages are not reached ---- */
    graphInit(&g, 4);
    addPage(&g, "a.com"); addPage(&g, "b.com"); addPage(&g, "c.com"); addPage(&g, "d.com");
    addLink(&g, 0, 1);
    addLink(&g, 2, 3);
    {
        int exp[] = {0,1};
        int ok = crawlMatches(&g, 0, 10, exp, 2, actual, sizeof actual);
        report(7, "Bonus: unreachable (disconnected) pages are not visited",
               "a>b and c>d only; start=0, depth=10",
               "count=2 order=[0,1]", actual, ok);
    }
    graphFree(&g);

    printf("\n  SUMMARY: %d passed, %d failed, %d total\n",
           testsPassed, testsFailed, testsPassed + testsFailed);
    printf("==========================================\n");
}

/* ------------------------------------------------------------------ */
/*                       TIMING BENCHMARK                             */
/* ------------------------------------------------------------------ */

/* Build a directed graph with n pages and about 3n links:
 * a ring (i -> i+1) guarantees every page is reachable, plus two
 * pseudo-random links per page. Uses unchecked inserts so building
 * 1,00,000 pages stays fast (addPage's O(V) duplicate check would be
 * too slow). Returns 1 / 0. */
static int buildBenchmarkGraph(Graph *g, int n) {
    if (!graphInit(g, n)) return 0;
    for (int i = 0; i < n; i++) {
        snprintf(g->pages[i].url, URL_LEN, "p%d", i);
        g->pages[i].head = NULL;
    }
    g->numPages = n;

    unsigned int state = 12345u;                   /* tiny deterministic RNG */
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) {
            int to;
            if (k == 0) to = (i + 1) % n;          /* ring link */
            else { state = state * 1664525u + 1013904223u; to = (int)((state >> 8) % (unsigned)n); }
            Edge *e = (Edge *)malloc(sizeof(Edge));
            if (!e) return 0;
            e->to = to;
            e->next = g->pages[i].head;            /* O(1) insert at head */
            g->pages[i].head = e;
            g->numLinks++;
        }
    }
    return 1;
}

static void runBenchmark(void) {
    const int sizes[3] = {1000, 10000, 100000};
    const int reps[3]  = {1000, 100, 10};   /* repeat small runs so clock() can measure them */
    double ms[3] = {0, 0, 0};
    long   ve[3] = {0, 0, 0};

    printf("\n========== BFS TIMING BENCHMARK (clock() from <time.h>) ==========\n");
    printf("  %-10s %-10s %-10s %-6s %-14s %-12s\n", "Pages(V)", "Links(E)", "V+E", "Runs", "Avg time (ms)", "ns per V+E");
    printf("  ----------------------------------------------------------------------\n");

    for (int s = 0; s < 3; s++) {
        Graph g;
        if (!buildBenchmarkGraph(&g, sizes[s])) {
            printf("  Out of memory while building n=%d\n", sizes[s]);
            graphFree(&g);
            return;
        }
        int visited = 0;
        clock_t t0 = clock();
        for (int r = 0; r < reps[s]; r++)
            visited = bfsCrawl(&g, 0, g.numPages, NULL, 0);   /* depth = V : full crawl */
        clock_t t1 = clock();

        ms[s] = 1000.0 * (double)(t1 - t0) / CLOCKS_PER_SEC / reps[s];
        ve[s] = (long)g.numPages + g.numLinks;
        printf("  %-10d %-10d %-10ld %-6d %-14.4f %-12.2f (visited %d)\n",
               g.numPages, g.numLinks, ve[s], reps[s], ms[s],
               ms[s] * 1.0e6 / (double)ve[s], visited);
        graphFree(&g);
    }

    printf("\n  Growth compared with the theoretical O(V + E):\n");
    for (int s = 1; s < 3; s++) {
        double tr = ms[s - 1] > 0 ? ms[s] / ms[s - 1] : 0;
        double vr = (double)ve[s] / (double)ve[s - 1];
        printf("    n=%-7d -> n=%-7d : V+E grew x%.1f, measured time grew x%.1f\n",
               sizes[s - 1], sizes[s], vr, tr);
    }
    printf("\n  Explanation:\n"
           "  * Theory: BFS does O(V + E) work, so a 10x larger graph (V+E grows 10x\n"
           "    here, since links scale with pages) should need ~10x more operations.\n"
           "  * Measured: time grows by MORE than 10x, but the 'ns per V+E' column\n"
           "    shows the cost of one unit of work rising only from the small-graph\n"
           "    level and then levelling off. The extra factor is a memory-hierarchy\n"
           "    effect, not extra operations: with random links and malloc'd edges,\n"
           "    a small graph fits in the CPU cache, while a graph with 1,00,000\n"
           "    pages does not, so each step waits longer for memory.\n"
           "  * So the operation count is linear in V+E (matches O(V + E)); the\n"
           "    wall-clock constant factor grows with cache misses. Exact times\n"
           "    depend on your CPU, compiler flags and system load.\n");
    printf("==================================================================\n");
}

/* ------------------------------------------------------------------ */
/*                      INPUT HELPERS (VALIDATION)                    */
/* ------------------------------------------------------------------ */

/* Read one line safely. Strips the newline and surrounding spaces.
 * Returns 0 on end-of-input (EOF), 1 otherwise. */
static int readLine(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, (int)size, stdin) == NULL) return 0;

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') buf[--len] = '\0';
    else { int c; while ((c = getchar()) != '\n' && c != EOF) { } }   /* discard overlong rest */

    while (len > 0 && (buf[len - 1] == ' ' || buf[len - 1] == '\t' || buf[len - 1] == '\r'))
        buf[--len] = '\0';
    size_t lead = 0;
    while (buf[lead] == ' ' || buf[lead] == '\t') lead++;
    if (lead) memmove(buf, buf + lead, strlen(buf + lead) + 1);
    return 1;
}

/* Read an integer in [lo, hi]. Returns 1 on success, 0 on bad input / EOF. */
static int readInt(const char *prompt, int lo, int hi, int *out) {
    char buf[INPUT_LEN];
    if (!readLine(prompt, buf, sizeof buf)) return 0;
    if (buf[0] == '\0') { printf("  Invalid input: please type a number.\n"); return 0; }
    char *end;
    long v = strtol(buf, &end, 10);
    if (*end != '\0') { printf("  Invalid input: '%s' is not a whole number.\n", buf); return 0; }
    if (v < lo || v > hi) { printf("  Invalid input: enter a number from %d to %d.\n", lo, hi); return 0; }
    *out = (int)v;
    return 1;
}

/* Read a URL: non-empty, no spaces, shorter than URL_LEN. */
static int readUrl(const char *prompt, char *buf, size_t size) {
    if (!readLine(prompt, buf, size)) return 0;
    if (buf[0] == '\0')               { printf("  Invalid URL: it cannot be empty.\n"); return 0; }
    if (strchr(buf, ' ') != NULL)     { printf("  Invalid URL: it cannot contain spaces.\n"); return 0; }
    if (strlen(buf) >= URL_LEN)       { printf("  Invalid URL: maximum %d characters.\n", URL_LEN - 1); return 0; }
    return 1;
}

static void printMenu(void) {
    printf("\n=========== WEB CRAWLER SIMULATOR (BFS) ===========\n");
    printf("  1. Add a web page (vertex)\n");
    printf("  2. Add a hyperlink between pages (directed edge)\n");
    printf("  3. Display the web graph\n");
    printf("  4. Load sample multi-page website (with cycles)\n");
    printf("  5. Run depth-limited BFS crawl from a seed URL\n");
    printf("  6. Run automated test cases\n");
    printf("  7. Run timing benchmark\n");
    printf("  8. Exit\n");
    printf("===================================================\n");
}

/* ------------------------------------------------------------------ */
/*                               MAIN                                 */
/* ------------------------------------------------------------------ */

int main(void) {
    Graph g;
    if (!graphInit(&g, 16)) { printf("Out of memory.\n"); return 1; }

    int choice;
    for (;;) {
        printMenu();
        if (!readInt("Enter your choice (1-8): ", 1, 8, &choice)) {
            if (feof(stdin)) break;      /* input closed -> leave cleanly */
            continue;                    /* bad input -> show menu again  */
        }

        if (choice == 1) {
            char url[INPUT_LEN];
            if (!readUrl("  Enter page URL: ", url, sizeof url)) { if (feof(stdin)) break; continue; }
            int r = addPage(&g, url);
            if (r == 1)      printf("  Page added as index %d.\n", g.numPages - 1);
            else if (r == 0) printf("  Page already exists (index %d). Duplicate ignored.\n", findPage(&g, url));
            else             printf("  Could not add page.\n");

        } else if (choice == 2) {
            if (g.numPages < 1) { printf("  Add at least one page first.\n"); continue; }
            char a[INPUT_LEN], b[INPUT_LEN];
            if (!readUrl("  From page URL: ", a, sizeof a)) { if (feof(stdin)) break; continue; }
            if (!readUrl("  To page URL  : ", b, sizeof b)) { if (feof(stdin)) break; continue; }
            int from = findPage(&g, a), to = findPage(&g, b);
            if (from < 0) { printf("  Page '%s' not found. Add it first (option 1).\n", a); continue; }
            if (to   < 0) { printf("  Page '%s' not found. Add it first (option 1).\n", b); continue; }
            int r = addLink(&g, from, to);
            if (r == 1)      printf("  Link added: %s -> %s\n", a, b);
            else if (r == 0) printf("  That hyperlink already exists. Duplicate ignored.\n");
            else             printf("  Could not add link.\n");

        } else if (choice == 3) {
            displayGraph(&g);

        } else if (choice == 4) {
            loadSampleSite(&g);
            printf("  Sample website loaded (%d pages, %d links). Seed suggestion: site.com/home\n",
                   g.numPages, g.numLinks);

        } else if (choice == 5) {
            if (g.numPages == 0) { printf("  The graph is empty. Add pages or load the sample (option 4).\n"); continue; }
            char url[INPUT_LEN];
            int depth;
            if (!readUrl("  Seed URL: ", url, sizeof url)) { if (feof(stdin)) break; continue; }
            int start = findPage(&g, url);
            if (start < 0) { printf("  Seed page '%s' is not in the graph.\n", url); continue; }
            if (!readInt("  Maximum depth (0 - 1000000): ", 0, MAX_DEPTH_INPUT, &depth)) { if (feof(stdin)) break; continue; }
            printf("\n  --- Crawl started from %s (depth limit %d) ---\n", url, depth);
            int c = bfsCrawl(&g, start, depth, NULL, 1);
            if (c < 0) printf("  Crawl failed (invalid input or out of memory).\n");
            else       printf("  --- Crawl finished: %d of %d page(s) visited ---\n", c, g.numPages);

        } else if (choice == 6) {
            runTests();

        } else if (choice == 7) {
            runBenchmark();

        } else {                         /* choice == 8 */
            break;
        }
    }

    graphFree(&g);
    printf("\nGoodbye! Crawler shut down cleanly.\n");
    return 0;
}
