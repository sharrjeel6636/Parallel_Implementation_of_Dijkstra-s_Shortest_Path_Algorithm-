import sqlite3
import random

def generate_graph(num_nodes, num_edges, db_name="graph.db"):
    conn = sqlite3.connect(db_name)
    cursor = conn.cursor()

    # Create tables
    cursor.execute("DROP TABLE IF EXISTS edges")
    cursor.execute("DROP TABLE IF EXISTS nodes")
    
    cursor.execute("""
        CREATE TABLE nodes (
            id INTEGER PRIMARY KEY
        )
    """)
    
    cursor.execute("""
        CREATE TABLE edges (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            source INTEGER,
            target INTEGER,
            weight INTEGER,
            FOREIGN KEY(source) REFERENCES nodes(id),
            FOREIGN KEY(target) REFERENCES nodes(id)
        )
    """)

    # Insert nodes
    nodes = list(range(num_nodes))
    cursor.executemany("INSERT INTO nodes (id) VALUES (?)", [(i,) for i in nodes])

    # Insert edges (ensure connectivity or just random)
    # To ensure connectivity, we can create a spanning tree first
    edges = set()
    for i in range(1, num_nodes):
        source = random.randint(0, i-1)
        target = i
        weight = random.randint(1, 100)
        edges.add((source, target, weight))

    # Add more random edges until we hit num_edges
    while len(edges) < num_edges:
        source = random.randint(0, num_nodes - 1)
        target = random.randint(0, num_nodes - 1)
        if source != target:
            weight = random.randint(1, 100)
            # Use tuple without weight for uniqueness check if needed, 
            # but here we just want 5000 records.
            edges.add((source, target, weight))

    cursor.executemany("INSERT INTO edges (source, target, weight) VALUES (?, ?, ?)", list(edges))

    conn.commit()
    conn.close()
    print(f"Database {db_name} created with {num_nodes} nodes and {len(edges)} edges.")
    
    export_to_txt(db_name, "graph_data.txt")

def export_to_txt(db_name, txt_name):
    conn = sqlite3.connect(db_name)
    cursor = conn.cursor()
    
    cursor.execute("SELECT COUNT(*) FROM nodes")
    num_nodes = cursor.fetchone()[0]
    
    cursor.execute("SELECT source, target, weight FROM edges")
    edges = cursor.fetchall()
    
    with open(txt_name, "w") as f:
        f.write(f"{num_nodes} {len(edges)}\n")
        for edge in edges:
            f.write(f"{edge[0]} {edge[1]} {edge[2]}\n")
    
    conn.close()
    print(f"Graph data exported to {txt_name}")

if __name__ == "__main__":
    # Requirements: minimum 5,000 records. 
    
    generate_graph(5000, 15000)
