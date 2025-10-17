
# B+ Tree Implementation with External Merge Sort in C

This project is a C-based implementation of a B+ Tree data structure designed to index and query a large dataset of university placement information. The primary goal is to demonstrate efficient data indexing, secondary indexing, and large-scale external sorting techniques using a real-world dataset (`yok_atlas.csv`).

The program provides a command-line interface to build the B+ Tree using two different methods—sequential insertion and bulk loading via external merge sort—and allows users to perform searches on the indexed data.

## Key Features

- **B+ Tree Construction:** Implements a B+ Tree where department names serve as keys. Each leaf node is linked to other leaf nodes to allow for efficient range queries.
- **Secondary Indexing:** Each leaf node (department) points to a sorted linked list of universities, ordered by placement score. This demonstrates a secondary indexing structure.
- **Two Insertion Methods:**
  - **Sequential Insertion:** Inserts records one-by-one into the tree while maintaining its balance and order.
  - **Bulk Loading:** Utilizes an **External Merge Sort** (specifically, a replacement selection sort) to pre-sort the entire dataset by department and score before efficiently building the tree. This method is optimized for constructing trees from large, out-of-memory datasets.
- **Performance Comparison:** The tool reports and compares key metrics for both insertion methods, including memory usage, tree height, number of node splits, and average record seek time.
- **Menu-Driven Interface:** A user-friendly menu allows for selecting the loading method, viewing performance metrics, and searching for specific records.

## Technologies and Concepts Demonstrated

- **Language:** C (compiled with GCC on Linux)
- **Core Data Structures:** B+ Tree, Linked Lists
- **Algorithms:** External Merge Sort (Replacement Selection Sort), Sequential Search, Tree Traversal
- **Key Concepts:**
  - Tree-based Indexing
  - Secondary Indexing
  - External Sorting for large datasets
  - Dynamic Memory Management in C

## Project Structure

- `bTree.c`: The main C source file containing the implementation of the B+ Tree, external merge sort, and the user interface logic.
- `yok_atlas.csv`: The input dataset containing university placement records (University Name, Department Name, Score).

## How to Use

1.  **Compile the program** using GCC on a Linux-based system:
    ```bash
    gcc bTree.c -o btree_indexer
    ```
2.  **Run the executable:**
    ```bash
    ./btree_indexer
    ```
3.  **Follow the on-screen menu:**
    - Choose between Sequential Insertion (1) and Bulk Loading (2).
    - After the tree is built, performance metrics will be displayed.
    - Follow the prompts to search for a university within a specific department by its rank.
