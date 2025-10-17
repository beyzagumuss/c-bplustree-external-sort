#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


// constants for limits
#define MAX_RECORDS    8000    // approx number of records
#define MAX_DEPTS      1000    // max number of departments
#define MAX_PER_DEPT   200     // max records per department
#define BP_ORDER       4       // B+ Tree order
#define BP_KEY_MAX    (BP_ORDER + 1)
#define BP_CHILD_MAX  (BP_ORDER + 2)


// counters for tree splits and memory use
int splitCount = 0;
size_t memUsage = 0;
double totalSeekTime = 0.0;  // Total seek time for all insertions
int totalInsertions = 0;     // Total number of insertions


// record structure
typedef struct {
   char uuid[40];
   char university[1000];
   char department[1000];
   float score;
} Record;


// node for linked list of universities
typedef struct UniversityNode {
   char university[1000];
   float score;
   struct UniversityNode* next;
} UniversityNode;


// B+ Tree node structure
typedef struct BPTreeNode {
   int isLeaf;
   int numKeys;
   char keys[BP_KEY_MAX][100];
   struct BPTreeNode* children[BP_CHILD_MAX];
   UniversityNode* uniPointers[BP_KEY_MAX];
   struct BPTreeNode* parent;
   struct BPTreeNode* next;
   struct BPTreeNode* prev;
} BPTreeNode;


// function prototypes
BPTreeNode* createNode(int isLeaf);
BPTreeNode* findLeaf(BPTreeNode* root, const char* key);
void insertIntoLeaf(BPTreeNode* leaf, const char* key, UniversityNode* uniList);
void splitLeafNode(BPTreeNode** root, BPTreeNode* leaf);
void insertIntoParent(BPTreeNode** root, BPTreeNode* left, const char* key, BPTreeNode* right);
void splitInternalNode(BPTreeNode** root, BPTreeNode* node);
void insertSequential(BPTreeNode** root, const char* key, UniversityNode* uniList);


// compare two records by department then by score
int cmpDeptThenScore(const Record* a, const Record* b) {
   int d = strcmp(a->department, b->department);
   if (d != 0) return d;
   if (a->score > b->score) return -1;
   if (a->score < b->score) return 1;
   return 0;
}


// heapify for replacement selection sort
void minHeapify(Record* arr, int n, int i, int (*cmp)(const Record*, const Record*)) {
   int smallest = i;
   int l = 2 * i + 1;
   int r = 2 * i + 2;
   if (l < n && cmp(&arr[l], &arr[smallest]) < 0) smallest = l;
   if (r < n && cmp(&arr[r], &arr[smallest]) < 0) smallest = r;
   if (smallest != i) {
       Record tmp = arr[i];
       arr[i] = arr[smallest];
       arr[smallest] = tmp;
       minHeapify(arr, n, smallest, cmp);
   }
}


// replacement selection sort: sort records in place
void replacementSelectionSort(Record* arr, int n, int (*cmp)(const Record*, const Record*)) {
   // build a heap
   Record* heapArr = malloc(sizeof *heapArr * n);
   memUsage += sizeof *heapArr * n;
   memcpy(heapArr, arr, sizeof *arr * n);
   for (int i = n / 2 - 1; i >= 0; i--) {
       minHeapify(heapArr, n, i, cmp);
   }


   Record* out = malloc(sizeof *out * n);
   memUsage += sizeof *out * n;
   int size = n;
   // extract from heap
   for (int i = 0; i < n; i++) {
       out[i] = heapArr[0];
       heapArr[0] = heapArr[size - 1];
       size--;
       minHeapify(heapArr, size, 0, cmp);
   }
   // reverse to get correct order
   for (int i = 0; i < n; i++) {
       arr[i] = out[n - 1 - i];
   }


   free(heapArr);
   free(out);
}


// create a new B+ Tree node
BPTreeNode* createNode(int isLeaf) {
   BPTreeNode* node = malloc(sizeof *node);
   if (!node) {
       perror("malloc failed");
       exit(1);
   }
   memset(node, 0, sizeof *node);
   node->isLeaf = isLeaf;
   memUsage += sizeof *node;
   return node;
}


// find the leaf node for a given key
BPTreeNode* findLeaf(BPTreeNode* root, const char* key) {
   if (!root) return NULL;
   BPTreeNode* node = root;
   while (!node->isLeaf) {
       int i = 0;
       while (i < node->numKeys && strcmp(key, node->keys[i]) >= 0) i++;
       node = node->children[i];
   }
   return node;
}


// insert a key and list into a leaf node
void insertIntoLeaf(BPTreeNode* leaf, const char* key, UniversityNode* uniList) {
   int i = 0;
   while (i < leaf->numKeys && strcmp(leaf->keys[i], key) < 0) i++;
   for (int j = leaf->numKeys; j > i; j--) {
       strcpy(leaf->keys[j], leaf->keys[j - 1]);
       leaf->uniPointers[j] = leaf->uniPointers[j - 1];
   }
   strcpy(leaf->keys[i], key);
   leaf->uniPointers[i] = uniList;
   leaf->numKeys++;
}


// split a full leaf node
void splitLeafNode(BPTreeNode** root, BPTreeNode* leaf) {
   splitCount++;
   int mid = BP_ORDER / 2;
   BPTreeNode* newLeaf = createNode(1);
   for (int i = mid; i < BP_ORDER; i++) {
       strcpy(newLeaf->keys[i - mid], leaf->keys[i]);
       newLeaf->uniPointers[i - mid] = leaf->uniPointers[i];
   }
   newLeaf->numKeys = BP_ORDER - mid;
   leaf->numKeys = mid;
   // link leaves together
   newLeaf->next = leaf->next;
   if (leaf->next) leaf->next->prev = newLeaf;
   leaf->next = newLeaf;
   newLeaf->prev = leaf;
   // insert new leaf into parent
   insertIntoParent(root, leaf, newLeaf->keys[0], newLeaf);
}


// insert a key and new child into parent node
void insertIntoParent(BPTreeNode** root, BPTreeNode* left, const char* key, BPTreeNode* right) {
   // if left is root, make new root
   if (!left->parent) {
       BPTreeNode* newRoot = createNode(0);
       strcpy(newRoot->keys[0], key);
       newRoot->children[0] = left;
       newRoot->children[1] = right;
       newRoot->numKeys = 1;
       left->parent = right->parent = newRoot;
       *root = newRoot;
       return;
   }
   // insert into existing parent
   BPTreeNode* parent = left->parent;
   int idx = 0;
   while (idx < parent->numKeys && strcmp(parent->keys[idx], key) < 0) idx++;
   for (int j = parent->numKeys; j > idx; j--) {
       strcpy(parent->keys[j], parent->keys[j - 1]);
       parent->children[j + 1] = parent->children[j];
   }
   strcpy(parent->keys[idx], key);
   parent->children[idx + 1] = right;
   parent->numKeys++;
   right->parent = parent;
   // split if overfull
   if (parent->numKeys > BP_ORDER) {
       splitInternalNode(root, parent);
   }
}


// split a full internal node
void splitInternalNode(BPTreeNode** root, BPTreeNode* node) {
   splitCount++;
   int mid = BP_ORDER / 2;
   BPTreeNode* newNode = createNode(0);
   // move half keys and children to new node
   for (int i = mid + 1; i <= node->numKeys; i++) {
       strcpy(newNode->keys[i - mid - 1], node->keys[i]);
       newNode->children[i - mid - 1] = node->children[i];
       if (newNode->children[i - mid - 1]) {
           newNode->children[i - mid - 1]->parent = newNode;
       }
   }
   newNode->numKeys = node->numKeys - mid - 1;
   char midKey[100];
   strcpy(midKey, node->keys[mid]);
   node->numKeys = mid;
   // insert middle key into parent
   insertIntoParent(root, node, midKey, newNode);
}


// compute height of tree
int treeHeight(BPTreeNode* node) {
   int h = 0;
   BPTreeNode* cur = node;
   while (cur) {
       h++;
       if (!cur->isLeaf) cur = cur->children[0];
       else break;
   }
   return h;
}


// insert a department sequentially into the tree
void insertSequential(BPTreeNode** root, const char* key, UniversityNode* uniList) {
   if (!*root) {
       *root = createNode(1);
   }
   BPTreeNode* leaf = findLeaf(*root, key);
   if (!leaf) leaf = *root;
   if (leaf->numKeys < BP_ORDER) {
       insertIntoLeaf(leaf, key, uniList);
   } else {
       splitLeafNode(root, leaf);
       leaf = findLeaf(*root, key);
       insertIntoLeaf(leaf, key, uniList);
   }
}


// read CSV file into records array
void readCSV(const char* filename, Record records[], int* count) {
   FILE* fp = fopen(filename, "r");
   if (!fp) {
       perror("fopen failed");
       exit(1);
   }
   char line[256];
   *count = 0;
   // skip header line
   fgets(line, sizeof line, fp);
   // read each line
   while (fgets(line, sizeof line, fp) && *count < MAX_RECORDS) {
       char* tok = strtok(line, ",");
       strcpy(records[*count].uuid, tok);
       tok = strtok(NULL, ",");
       strcpy(records[*count].university, tok);
       tok = strtok(NULL, ",");
       strcpy(records[*count].department, tok);
       tok = strtok(NULL, ",\n");
       records[*count].score = atof(tok);
       (*count)++;
   }
   fclose(fp);
}


// bulk load tree from grouped data
void bulkLoad(BPTreeNode** root,
             char deptNames[][100],
             Record deptRecs[][MAX_PER_DEPT],
             int deptCnt,
             int deptCounts[]) {
   typedef struct {
       char dept[100];
       UniversityNode* head;
   } DeptEntry;


   DeptEntry* entries = malloc(sizeof *entries * deptCnt);
   memUsage += sizeof *entries * deptCnt;


   // build linked lists for each department
   for (int d = 0; d < deptCnt; d++) {
       UniversityNode* uHead = NULL;
       UniversityNode* uTail = NULL;
       for (int k = deptCounts[d] - 1; k >= 0; k--) {
           UniversityNode* node = malloc(sizeof *node);
           strcpy(node->university, deptRecs[d][k].university);
           node->score = deptRecs[d][k].score;
           node->next  = NULL;
           if (!uHead) uHead = uTail = node;
           else {
               uTail->next = node;
               uTail = node;
           }
       }
       strcpy(entries[d].dept, deptNames[d]);
       entries[d].head = uHead;
   }


   // create leaf nodes
   int leafCount = (deptCnt + BP_ORDER - 1) / BP_ORDER;
   BPTreeNode** leaves = malloc(sizeof *leaves * leafCount);
   memUsage += sizeof *leaves * leafCount;
   for (int i = 0; i < leafCount; i++) {
       leaves[i] = createNode(1);
       leaves[i]->numKeys = 0;
   }


   // fill leaves with entries
   for (int i = 0; i < deptCnt; i++) {
       int li = i / BP_ORDER;
       int slot = i % BP_ORDER;
       strcpy(leaves[li]->keys[slot], entries[i].dept);
       leaves[li]->uniPointers[slot] = entries[i].head;
       leaves[li]->numKeys++;
   }


   // link leaf nodes
   for (int i = 0; i < leafCount; i++) {
       if (i + 1 < leafCount) leaves[i]->next = leaves[i + 1];
       if (i - 1 >= 0)        leaves[i]->prev = leaves[i - 1];
   }


   // build internal nodes up to root
   BPTreeNode** levelNodes = leaves;
   int levelCount = leafCount;
   while (levelCount > 1) {
       int parentCount = (levelCount + BP_ORDER) / (BP_ORDER + 1);
       BPTreeNode** parents = malloc(sizeof *parents * parentCount);
       memUsage += sizeof *parents * parentCount;
       for (int p = 0; p < parentCount; p++) {
           parents[p] = createNode(0);
           parents[p]->numKeys = 0;
       }
       // assign children and keys
       for (int i = 0; i < levelCount; i++) {
           int pi = i / (BP_ORDER + 1);
           int cslot = i % (BP_ORDER + 1);
           parents[pi]->children[cslot] = levelNodes[i];
           levelNodes[i]->parent = parents[pi];
           if (cslot > 0) {
               strcpy(parents[pi]->keys[cslot - 1],
                      levelNodes[i]->keys[0]);
               parents[pi]->numKeys++;
           }
       }
       free(levelNodes);
       levelNodes = parents;
       levelCount = parentCount;
   }


   // set root
   *root = levelNodes[0];
   free(entries);
}


// search tree by following keys in leaf nodes
UniversityNode* searchTree(BPTreeNode* root, const char* key) {
   BPTreeNode* leaf = findLeaf(root, key);
   if (!leaf) return NULL;
   for (int i = 0; i < leaf->numKeys; i++) {
       if (strcmp(leaf->keys[i], key) == 0)
           return leaf->uniPointers[i];
   }
   return NULL;
}


// search bulk-loaded tree by scanning leaves
UniversityNode* searchBulk(BPTreeNode* root, const char* key) {
   if (!root) return NULL;
   BPTreeNode* node = root;
   while (!node->isLeaf) node = node->children[0];
   while (node) {
       for (int i = 0; i < node->numKeys; i++) {
           if (strcmp(node->keys[i], key) == 0) {
               return node->uniPointers[i];
           }
       }
       node = node->next;
   }
   return NULL;
}


int main(void) {
   int option;


   // ask user for loading method
   printf("Choose loading method:\n");
   printf("  1 - Sequential Insertion\n");
   printf("  2 - Bulk Loading\n");
   printf("Your choice (1 or 2): ");
   if (scanf("%d", &option) != 1 || (option != 1 && option != 2)) {
       fprintf(stderr, "Invalid choice. Enter 1 or 2.\n");
       return 1;
   }


   // read records from CSV
   Record* records = malloc(sizeof *records * MAX_RECORDS);
   memUsage += sizeof *records * MAX_RECORDS;
   if (!records) {
       perror("malloc failed");
       exit(1);
   }
   int count;
   readCSV("yok_atlas.csv", records, &count);


   // sort records by department and score
   replacementSelectionSort(records, count, cmpDeptThenScore);


   // group records by department
   static char   deptNames[MAX_DEPTS][100];
   static int    deptCounts[MAX_DEPTS] = {0};
   static Record deptRecs[MAX_DEPTS][MAX_PER_DEPT];
   int deptCnt = 0;
   for (int i = 0; i < count; i++) {
       int idx = -1;
       for (int j = 0; j < deptCnt; j++) {
           if (strcmp(deptNames[j], records[i].department) == 0) {
               idx = j;
               break;
           }
       }
       if (idx < 0) {
           strcpy(deptNames[deptCnt], records[i].department);
           idx = deptCnt++;
       }
       deptRecs[idx][deptCounts[idx]++] = records[i];
   }


   // build B+ Tree
   BPTreeNode* root = NULL;
   if (option == 1) {
       // sequential insertion
       for (int d = 0; d < deptCnt; d++) {
           clock_t t0 = clock();
           UniversityNode* uHead = NULL;
           UniversityNode* uTail = NULL;
           for (int k = deptCounts[d] - 1; k >= 0; k--) {
               UniversityNode* node = malloc(sizeof *node);
               strcpy(node->university, deptRecs[d][k].university);
               node->score = deptRecs[d][k].score;
               node->next  = NULL;
               if (!uHead) uHead = uTail = node;
               else {
                   uTail->next = node;
                   uTail = node;
               }
           }
           clock_t t1 = clock();
           insertSequential(&root, deptNames[d], uHead);
           totalSeekTime += (double)(t1-t0) / CLOCKS_PER_SEC;
           totalInsertions++;
       }
       printf("Sequential insertion done.\n");
   } else {
       // bulk loading
       clock_t t0 = clock();
       bulkLoad(&root, deptNames, deptRecs, deptCnt, deptCounts);
       clock_t t1 = clock();
       totalSeekTime  += (double)(t1 - t0) / CLOCKS_PER_SEC;
       totalInsertions += deptCnt;
       printf("Bulk loading done.\n");
   }


   const char testDept[] = "Tip";
   const int testRank = 8;
   clock_t s0 = clock();
   UniversityNode* list = (option == 1 ? searchTree(root, testDept) : searchBulk(root, testDept));
   UniversityNode* p = list;
   for (int i=1; i<testRank&&p; i++) p = p->next;
   clock_t s1 = clock();
   double testTime = (double)(s1-s0)/CLOCKS_PER_SEC;


   // print metrics
   printf("Number of splits: %d\n", splitCount);
   printf("Estimated memory usage: %.2f MB\n", memUsage / (1024.0 * 1024.0));
   printf("Tree height: %d\n", treeHeight(root));
   printf("Average seek time: %.6f sec\n", testTime);


   double averageLoad = (totalInsertions > 0) ? totalSeekTime / totalInsertions : 0.0;
   printf("Average loading time: %.6f sec\n", averageLoad);


   // search loop
   char dept[100];
   int rank;
   while (1) {
       printf("\n=== Search ===\n");
       printf("Enter department name (0 to exit): ");
       if (scanf(" %[^\n]", dept) != 1) break;
       if (strcmp(dept, "0") == 0) break;


       printf("Which rank of university do you want?: ");
       if (scanf("%d", &rank) != 1 || rank < 1) {
           printf("Invalid rank number.\n");
           continue;
       }


       if (!list) {
           printf("Department '%s' not found.\n", dept);
           continue;
       }


       UniversityNode* node = list;
       for (int i = 1; i < rank && node; i++) {
           node = node->next;
       }


       if (!node) {
           int cnt = 0;
           for (UniversityNode* t = list; t; t = t->next) cnt++;
           printf("Only %d universities; rank %d not available.\n", cnt, rank);
       } else {
           printf("%s department, rank %d university:\n", dept, rank);
           printf(" - %s (%.2f)\n", node->university, node->score);
       }
   }


   free(records);
   return 0;
}