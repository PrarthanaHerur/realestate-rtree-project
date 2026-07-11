# 🏡 Real Estate Property Search System using R-Tree

A command-line based **Real Estate Property Search System** implemented in **C**, utilizing the **R-Tree spatial indexing data structure** for efficient location-based property searches. The project supports property insertion, deletion, range queries, nearest neighbor search, and result sorting based on various criteria.

---

## 📌 Overview

Traditional property search requires scanning every available listing, which becomes inefficient as the dataset grows.

This project solves that problem by implementing an **R-Tree**, a hierarchical spatial indexing data structure widely used in Geographic Information Systems (GIS), mapping applications, and spatial databases.

The application allows users to efficiently store and search real estate properties based on geographical coordinates while also providing sorting and ranking capabilities.

---

## 🚀 Features

- Add new properties to the R-Tree
- Delete properties by ID
- Perform location-based range searches
- Find the nearest property to a given location
- Sort search results by:
  - Price (Ascending)
  - Price (Descending)
  - Area
  - Number of Bedrooms
- Dynamic maintenance of Minimum Bounding Rectangles (MBRs)
- Interactive Command Line Interface (CLI)

---

## 🛠️ Tech Stack

- **Language:** C
- **Data Structure:** R-Tree
- **Algorithms:**
  - Spatial Indexing
  - Nearest Neighbor Search
  - Range Query Search
  - qsort() for Sorting

---

## 📂 Project Structure

```
realestate_rtree.c
README.md
```

---

## ⚙️ Core Functionalities

### 1. Property Insertion
- Inserts a property into the appropriate leaf node.
- Uses the **least enlargement heuristic** to choose the optimal subtree.
- Updates Minimum Bounding Rectangles after insertion.

---

### 2. Property Deletion
- Deletes a property using its unique ID.
- Recomputes affected node MBRs after deletion.

---

### 3. Range Search
Searches for all properties lying within a user-defined rectangular region.

Example:

```
xmin ymin xmax ymax
```

Returns all matching properties inside the specified boundary.

---

### 4. Nearest Neighbor Search

Finds the property closest to the user's specified coordinates.

Uses:

- Euclidean Distance
- Bounding Box pruning for improved efficiency

---

### 5. Property Ranking

Search results can be ranked using:

- Price (Low → High)
- Price (High → Low)
- Area (Largest First)
- Bedrooms (Highest First)

---

## 📊 Data Stored for Each Property

Each property contains:

- Property ID
- Property Title
- X Coordinate
- Y Coordinate
- Price
- Area
- Number of Bedrooms

---

## 🧠 Data Structures Used

### Bounding Box

Represents the spatial extent of a property or node.

```c
typedef struct {
    double x_min;
    double y_min;
    double x_max;
    double y_max;
} BoundingBox;
```

---

### Property

Stores information related to a property listing.

---

### R-Tree Node

Each node stores:

- Child nodes (internal node)
- Property pointers (leaf node)
- Minimum Bounding Rectangle (MBR)
- Parent pointer

---

## 📈 Time Complexity

| Operation | Complexity |
|------------|------------|
| Insert | O(log n) average |
| Delete | O(log n) average |
| Range Query | O(log n + k) |
| Nearest Neighbor | O(log n) average |
| Sorting Results | O(k log k) |

*k = number of search results*

---

## ▶️ How to Compile

Using GCC:

```bash
gcc realestate_rtree.c -o realestate -lm
```

---

## ▶️ Run

```bash
./realestate
```

---

## 📋 Menu

```
1. Insert Property
2. Range Search
3. Nearest Neighbor Search
4. Delete Property
5. Print All Properties
6. Print Root MBR
0. Exit
```

---

## 💡 Sample Dataset

The application is initialized with sample properties such as:

- Green View Apartment
- LakeSide Villa
- City Center Flat
- Budget Studio
- Countryside House
- Riverside Condo
- Hilltop Cottage
- Suburb Bungalow

These can be modified or extended as needed.

---

## 📚 Learning Outcomes

This project helped in understanding:

- Spatial Data Structures
- R-Tree Indexing
- Bounding Rectangles
- Recursive Tree Traversal
- Geometric Search Algorithms
- Sorting using qsort()
- Memory Management in C
- Command-Line Application Development

---

## 🔮 Future Improvements

- Support larger datasets using file storage
- Interactive map visualization
- GUI-based interface
- Property filtering by price, area, and amenities
- Self-balancing R-Tree improvements
- Database integration (MySQL/PostgreSQL)
- Support for real-world latitude and longitude coordinates

---

## 👩‍💻 Author

**Prarthana Herur**

Computer Science Undergraduate  
PES University

GitHub: https://github.com/PrarthanaHerur
