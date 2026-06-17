# Parallel Dijkstra — Web Frontend Chalane Ka Tareeqa

Ye ek real web frontend hai jo aapke `dijkstra_parallel.cpp` (OpenMP + SQLite) ko
seedha chalata hai — koi fake/hardcoded numbers nahi hain, jo bhi UI mein dikhega
wo program ka asal output hai.

## Kaise kaam karta hai

1. `app.py` (Flask backend) start hote hi `dijkstra_parallel.cpp` ko compile karta
   hai (agar binary already nahi hai ya source change hua hai).
2. Browser mein jab aap "Run Dijkstra" dabate hain, backend asal binary ko
   `./dijkstra_parallel <dest> <source> <threads>` ke saath chalata hai, uska
   stdout parse karta hai, aur JSON wapas bhejta hai.
3. Frontend (`static/index.html`) wahi JSON le ke path diagram, performance cards,
   aur scalability chart banata hai.

**Note:** Maine `dijkstra_parallel.cpp` ke `main()` mein 2 chhoti tabdeeliyan ki
hain (backward-compatible): ab ye source node aur thread count bhi command-line
args (`argv[2]`, `argv[3]`) se le sakta hai, taake frontend ke controls asal mein
kaam karein. Pehle se jo `argv[1]` (destination) tha wo waisa hi hai.

---

## Step 1 — Requirements install karein

```bash
pip install -r requirements.txt
```

(Ya seedha: `pip install flask`)

C++ compiler bhi chahiye (jo aap pehle se use kar rahe the):
- **Windows:** MinGW-w64 (g++ with OpenMP)
- **Linux/macOS:** `sudo apt install g++` (Ubuntu/Debian) — OpenMP g++ ke sath
  pehle se aata hai.

## Step 2 — App chalayein

```bash
python app.py
```

Pehli baar chalane par ye terminal mein dikhega:

```
[build] compiling: g++ dijkstra_parallel.cpp -O2 -fopenmp -lsqlite3 -o dijkstra_parallel
[build] success -> dijkstra_parallel
```

Agar compile fail ho jaye (e.g. g++ PATH mein nahi hai), terminal aur browser
dono mein clear error message dikhega.

## Step 3 — Browser kholain

```
http://127.0.0.1:5000
```

Source node, destination node, aur threads choose karein, "Run Dijkstra"
dabayein — real path, real timings, aur real scalability chart milega.

---

## Manual compile (agar auto-build fail ho)

**Linux/macOS:**
```bash
g++ dijkstra_parallel.cpp -O2 -fopenmp -lsqlite3 -o dijkstra_parallel
```

**Windows (MinGW):**
```bash
g++ dijkstra_parallel.cpp -I. -L. -lsqlite3 -fopenmp -O2 -static -o dijkstra_parallel.exe
```

Binary ko `app.py` ke sath wali directory mein hi rakhein (`graph.db` bhi wahin
hona chahiye).

## Graph regenerate karna ho

```bash
python generate_graph.py
```

Ye naya `graph.db` aur `graph_data.txt` banayega (2000 nodes, 6000+ edges).
