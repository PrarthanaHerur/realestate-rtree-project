/* realestate_rtree.c
 *
 * Real Estate Property Search System
 * - R-tree (spatial index) for locations
 * - Array + qsort for sorting/ranking results
 *
 * Simplified R-tree implementation (MAX_ENTRIES = 4)
 

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_ENTRIES 4   // max children/properties per node (M)
#define MIN_ENTRIES 2   // min children per node (m)
#define MAX_RESULTS 1024


typedef struct {
    double x_min, y_min;
    double x_max, y_max;
} BoundingBox;

typedef struct {
    int id;
    char title[64];
    double x, y;     // coordinates (spatial)
    double price;
    double area;
    int bedrooms;
} Property;

typedef struct RTreeNode {
    int is_leaf;
    int count; // number of entries (children or properties)
    BoundingBox mbr; // MBR for the node
    struct RTreeNode* children[MAX_ENTRIES]; // child nodes (if not leaf)
    Property* properties[MAX_ENTRIES];       // properties (if leaf)
    struct RTreeNode* parent;
} RTreeNode;

/* ---------- Utility functions ---------- */

static double min_double(double a, double b) { return (a < b) ? a : b; }
static double max_double(double a, double b) { return (a > b) ? a : b; }

BoundingBox bbox_of_property(Property* p) {
    BoundingBox b;
    b.x_min = p->x; b.x_max = p->x;
    b.y_min = p->y; b.y_max = p->y;
    return b;
}

BoundingBox combine_bbox(const BoundingBox *a, const BoundingBox *b) {
    BoundingBox r;
    r.x_min = min_double(a->x_min, b->x_min);
    r.y_min = min_double(a->y_min, b->y_min);
    r.x_max = max_double(a->x_max, b->x_max);
    r.y_max = max_double(a->y_max, b->y_max);
    return r;
}

double bbox_area(const BoundingBox *b) {
    double w = b->x_max - b->x_min;
    double h = b->y_max - b->y_min;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    return w * h;
}

double enlargement_needed(const BoundingBox *current, const BoundingBox *extra) {
    BoundingBox combined = combine_bbox(current, extra);
    return bbox_area(&combined) - bbox_area(current);
}

double point_distance(double x1, double y1, double x2, double y2) {
    double dx = x1 - x2, dy = y1 - y2;
    return sqrt(dx*dx + dy*dy);
}

/* Distance from point to rectangle (0 if point inside) */
double distance_point_to_bbox(double x, double y, const BoundingBox *b) {
    double dx = 0, dy = 0;
    if (x < b->x_min) dx = b->x_min - x;
    else if (x > b->x_max) dx = x - b->x_max;
    if (y < b->y_min) dy = b->y_min - y;
    else if (y > b->y_max) dy = y - b->y_max;
    return sqrt(dx*dx + dy*dy);
}

/* ---------- R-tree basic node ops ---------- */

RTreeNode* create_node(int is_leaf) {
    RTreeNode* n = (RTreeNode*) malloc(sizeof(RTreeNode));
    n->is_leaf = is_leaf;
    n->count = 0;
    n->parent = NULL;
    // initialize mbr to inverted large box so first combine works
    n->mbr.x_min = 1e300; n->mbr.y_min = 1e300;
    n->mbr.x_max = -1e300; n->mbr.y_max = -1e300;
    for (int i=0;i<MAX_ENTRIES;i++) {
        n->children[i] = NULL;
        n->properties[i] = NULL;
    }
    return n;
}

/* update node's MBR from its entries */
void recompute_node_mbr(RTreeNode* n) {
    if (n->count == 0) {
        n->mbr.x_min = 1e300;
        n->mbr.y_min = 1e300;
        n->mbr.x_max = -1e300;
        n->mbr.y_max = -1e300;
        return;
    }
    BoundingBox b;
    if (n->is_leaf) {
        b = bbox_of_property(n->properties[0]);
        for (int i=1;i<n->count;i++) {
            BoundingBox bi = bbox_of_property(n->properties[i]);
            b = combine_bbox(&b, &bi);
        }
    } else {
        b = n->children[0]->mbr;
        for (int i=1;i<n->count;i++) {
            b = combine_bbox(&b, &n->children[i]->mbr);
        }
    }
    n->mbr = b;
}

/* add child node (internal) */
void add_child_to_node(RTreeNode* node, RTreeNode* child) {
    if (node->count >= MAX_ENTRIES) {
        fprintf(stderr, "add_child_to_node: node full\n");
        return;
    }
    node->children[node->count] = child;
    child->parent = node;
    node->count++;
    if (node->count == 1) node->mbr = child->mbr;
    else node->mbr = combine_bbox(&node->mbr, &child->mbr);
}

/* add property to leaf node */
void add_property_to_node(RTreeNode* node, Property* p) {
    if (!node->is_leaf) {
        fprintf(stderr, "add_property_to_node: node is not leaf\n");
        return;
    }
    if (node->count >= MAX_ENTRIES) {
        fprintf(stderr, "add_property_to_node: leaf full\n");
        return;
    }
    node->properties[node->count] = p;
    node->count++;
    BoundingBox pb = bbox_of_property(p);
    if (node->count == 1) node->mbr = pb;
    else node->mbr = combine_bbox(&node->mbr, &pb);
}

/* remove property from leaf node by index; returns pointer removed */
Property* remove_property_from_node_at(RTreeNode* node, int idx) {
    if (!node->is_leaf || idx < 0 || idx >= node->count) return NULL;
    Property* p = node->properties[idx];
    // shift
    for (int i=idx;i<node->count-1;i++) node->properties[i] = node->properties[i+1];
    node->properties[node->count-1] = NULL;
    node->count--;
    recompute_node_mbr(node);
    return p;
}

/* remove child from internal node at index */
RTreeNode* remove_child_from_node_at(RTreeNode* node, int idx) {
    if (node->is_leaf || idx < 0 || idx >= node->count) return NULL;
    RTreeNode* c = node->children[idx];
    for (int i=idx;i<node->count-1;i++) node->children[i] = node->children[i+1];
    node->children[node->count-1] = NULL;
    node->count--;
    recompute_node_mbr(node);
    if (c) c->parent = NULL;
    return c;
}

/* ---------- Split function (simple half-split) ---------- */
/* For simplicity: sort entries by x-center and split into two halves.
   Works for both leaf and internal nodes.
*/
int compare_center_x_props(const void* a, const void* b) {
    Property* pa = *(Property**)a;
    Property* pb = *(Property**)b;
    double ca = pa->x;
    double cb = pb->x;
    if (ca < cb) return -1;
    if (ca > cb) return 1;
    return 0;
}
int compare_center_x_children(const void* a, const void* b) {
    RTreeNode* na = *(RTreeNode**)a;
    RTreeNode* nb = *(RTreeNode**)b;
    double ca = (na->mbr.x_min + na->mbr.x_max)/2.0;
    double cb = (nb->mbr.x_min + nb->mbr.x_max)/2.0;
    if (ca < cb) return -1;
    if (ca > cb) return 1;
    return 0;
}

/* split node into node (keeps first half) and returns new node with second half */
RTreeNode* split_node(RTreeNode* node) {
    if (node->count <= MAX_ENTRIES) return NULL;
    int is_leaf = node->is_leaf;
    int total = node->count;
    int half = total/2; if (half < MIN_ENTRIES) half = MIN_ENTRIES;
    RTreeNode* new_node = create_node(is_leaf);
    // temp arrays
    if (is_leaf) {
        Property* temp[MAX_ENTRIES+1];
        for (int i=0;i<total;i++) temp[i] = node->properties[i];
        // last one may be null if count > MAX (we call split_node after overflow)
        // sort by x
        qsort(temp, total, sizeof(Property*), compare_center_x_props);
        // keep first half in node, move rest to new_node
        node->count = 0;
        node->mbr.x_min = 1e300; node->mbr.y_min = 1e300; node->mbr.x_max = -1e300; node->mbr.y_max = -1e300;
        for (int i=0;i<half;i++) add_property_to_node(node, temp[i]);
        for (int i=half;i<total;i++) add_property_to_node(new_node, temp[i]);
    } else {
        RTreeNode* temp[MAX_ENTRIES+1];
        for (int i=0;i<total;i++) temp[i] = node->children[i];
        qsort(temp, total, sizeof(RTreeNode*), compare_center_x_children);
        node->count = 0;
        node->mbr.x_min = 1e300; node->mbr.y_min = 1e300; node->mbr.x_max = -1e300; node->mbr.y_max = -1e300;
        for (int i=0;i<half;i++) add_child_to_node(node, temp[i]);
        for (int i=half;i<total;i++) add_child_to_node(new_node, temp[i]);
    }
    // parent will be set by caller
    return new_node;
}

/* ---------- R-tree insertion (choose leaf, adjust, split) ---------- */

RTreeNode* choose_leaf(RTreeNode* root, Property* p) {
    RTreeNode* node = root;
    BoundingBox pb = bbox_of_property(p);
    while (!node->is_leaf) {
        // choose child that requires least enlargement, tie break by smallest area
        double bestEnlargement = 1e300;
        double bestArea = 1e300;
        int bestIndex = -1;
        for (int i=0;i<node->count;i++) {
            BoundingBox *cb = &node->children[i]->mbr;
            double enlargement = enlargement_needed(cb, &pb);
            double area = bbox_area(cb);
            if (enlargement < bestEnlargement || (enlargement == bestEnlargement && area < bestArea)) {
                bestEnlargement = enlargement;
                bestArea = area;
                bestIndex = i;
            }
        }
        node = node->children[bestIndex];
    }
    return node;
}

/* adjust tree after insertion; handle split propagation */
RTreeNode* adjust_tree_insert(RTreeNode* root, RTreeNode* node, RTreeNode* newNode) {
    // newNode may be NULL if no split at this level
    while (node != NULL) {
        recompute_node_mbr(node);
        if (newNode != NULL) {
            // need to insert newNode into parent
            RTreeNode* parent = node->parent;
            if (parent == NULL) {
                // create new root
                RTreeNode* newRoot = create_node(0); // internal
                add_child_to_node(newRoot, node);
                add_child_to_node(newRoot, newNode);
                newRoot->parent = NULL;
                node->parent = newRoot;
                newNode->parent = newRoot;
                return newRoot;
            } else {
                add_child_to_node(parent, newNode);
                newNode->parent = parent;
                if (parent->count > MAX_ENTRIES) {
                    // split parent
                    RTreeNode* split = split_node(parent);
                    newNode = split;
                    node = parent;
                    continue; // propagate
                } else {
                    newNode = NULL;
                    node = parent;
                }
            }
        } else {
            node = node->parent;
        }
    }
    return root;
}

/* top-level insert property into R-tree */
RTreeNode* insert_rtree(RTreeNode* root, Property* p) {
    if (root == NULL) {
        root = create_node(1); // leaf
    }
    RTreeNode* leaf = choose_leaf(root, p);
    add_property_to_node(leaf, p);
    RTreeNode* newNode = NULL;
    if (leaf->count > MAX_ENTRIES) {
        newNode = split_node(leaf);
    }
    // propagate adjustments
    root = adjust_tree_insert(root, leaf, newNode);
    return root;
}

/* ---------- R-tree deletion (simplified) ---------- */
/* This implementation performs find-and-remove on leaf.
   It does not implement full node reinsertion for underflows.
   If a node becomes empty, it is removed (and parent updated).
*/
RTreeNode* find_leaf_for_property(RTreeNode* node, int propertyID) {
    if (node == NULL) return NULL;
    if (node->is_leaf) {
        for (int i=0;i<node->count;i++) {
            if (node->properties[i]->id == propertyID) return node;
        }
        return NULL;
    } else {
        for (int i=0;i<node->count;i++) {
            
            RTreeNode* res = find_leaf_for_property(node->children[i], propertyID);
            if (res) return res;
        }
        return NULL;
    }
}

RTreeNode* delete_rtree(RTreeNode* root, int propertyID) {
    if (root == NULL) return NULL;
    RTreeNode* leaf = find_leaf_for_property(root, propertyID);
    if (!leaf) {
        printf("Property ID %d not found in R-tree.\n", propertyID);
        return root;
    }
    int idx = -1;
    for (int i=0;i<leaf->count;i++) {
        if (leaf->properties[i]->id == propertyID) { idx = i; break; }
    }
    if (idx == -1) return root;
    remove_property_from_node_at(leaf, idx);
    // if leaf becomes empty and is root -> delete it
    if (leaf->count == 0 && leaf->parent == NULL) {
        // free leaf? keep root as empty tree (NULL)
        free(leaf);
        return NULL;
    }
    
    RTreeNode* cur = leaf;
    while (cur != NULL) {
        recompute_node_mbr(cur);
        cur = cur->parent;
    }
    return root;
}

/* ---------- Range Query ---------- */

typedef struct {
    Property* items[MAX_RESULTS];
    int size;
} ResultList;

void init_result_list(ResultList* r) { r->size = 0; }
void add_result(ResultList* r, Property* p) { if (r->size < MAX_RESULTS) r->items[r->size++] = p; }

int bbox_intersect(const BoundingBox *a, const BoundingBox *b) {
    if (a->x_max < b->x_min || a->x_min > b->x_max) return 0;
    if (a->y_max < b->y_min || a->y_min > b->y_max) return 0;
    return 1;
}

void range_search_rtree(RTreeNode* node, const BoundingBox *range, ResultList* out) {
    if (node == NULL) return;
    if (!bbox_intersect(&node->mbr, range)) return;
    if (node->is_leaf) {
        for (int i=0;i<node->count;i++) {
            BoundingBox pb = bbox_of_property(node->properties[i]);
            if (bbox_intersect(&pb, range)) add_result(out, node->properties[i]);
        }
    } else {
        for (int i=0;i<node->count;i++) range_search_rtree(node->children[i], range, out);
    }
}

/* ---------- Nearest Neighbor (recursive with pruning) ---------- */

void nearest_neighbor_rtree(RTreeNode* node, double qx, double qy, Property** bestP, double* bestDist) {
    if (node == NULL) return;
    // compute distance from query to node mbr
    double dnode = distance_point_to_bbox(qx, qy, &node->mbr);
    if (dnode > *bestDist) return; // prune
    if (node->is_leaf) {
        for (int i=0;i<node->count;i++) {
            Property* p = node->properties[i];
            double d = point_distance(qx, qy, p->x, p->y);
            if (d < *bestDist) {
                *bestDist = d;
                *bestP = p;
            }
        }
    } else {
        // visit children in order of increasing bbox distance
        // build small array
        int n = node->count;
        int idxs[MAX_ENTRIES];
        double ds[MAX_ENTRIES];
        for (int i=0;i<n;i++) {
            idxs[i] = i;
            ds[i] = distance_point_to_bbox(qx, qy, &node->children[i]->mbr);
        }
        // simple selection sort by ds
        for (int i=0;i<n-1;i++) {
            int mi = i;
            for (int j=i+1;j<n;j++) if (ds[j] < ds[mi]) mi = j;
            if (mi != i) {
                double td = ds[i]; ds[i] = ds[mi]; ds[mi] = td;
                int ti = idxs[i]; idxs[i] = idxs[mi]; idxs[mi] = ti;
            }
        }
        for (int i=0;i<n;i++) {
            if (ds[i] > *bestDist) break; // remaining children can't improve
            nearest_neighbor_rtree(node->children[idxs[i]], qx, qy, bestP, bestDist);
        }
    }
}

/* ---------- Sorting and ranking using qsort ---------- */

int cmp_price_asc(const void* a, const void* b) {
    Property* pa = *(Property**)a;
    Property* pb = *(Property**)b;
    if (pa->price < pb->price) return -1;
    if (pa->price > pb->price) return 1;
    return 0;
}
int cmp_price_desc(const void* a, const void* b) {
    return -cmp_price_asc(a,b);
}
int cmp_area_desc(const void* a, const void* b) {
    Property* pa = *(Property**)a;
    Property* pb = *(Property**)b;
    if (pa->area > pb->area) return -1;
    if (pa->area < pb->area) return 1;
    return 0;
}
int cmp_bedrooms_desc(const void* a, const void* b) {
    Property* pa = *(Property**)a;
    Property* pb = *(Property**)b;
    return pb->bedrooms - pa->bedrooms;
}

/* print a property */
void print_property(Property* p) {
    if (!p) return;
    printf("ID:%d  %s  (x=%.2f,y=%.2f)  price=%.2f  area=%.2f  bed=%d\n",
           p->id, p->title, p->x, p->y, p->price, p->area, p->bedrooms);
}

/* ---------- Simple in-memory property store for demo ---------- */
#define PROP_STORE_CAP 1000
Property prop_store[PROP_STORE_CAP];
int prop_store_count = 0;

/* create and add property to store; returns pointer */
Property* create_property(int id, const char* title, double x, double y, double price, double area, int bed) {
    if (prop_store_count >= PROP_STORE_CAP) return NULL;
    Property* p = &prop_store[prop_store_count++];
    p->id = id;
    strncpy(p->title, title, sizeof(p->title)-1);
    p->title[sizeof(p->title)-1] = '\0';
    p->x = x; p->y = y; p->price = price; p->area = area; p->bedrooms = bed;
    return p;
}

/* ---------- Demo / CLI ---------- */

void seed_demo(RTreeNode** root) {
    // few demo properties
    Property* p;
    p = create_property(1, "Green View Apartment", 10, 10, 5000000, 1200, 3); *root = insert_rtree(*root, p);
    p = create_property(2, "LakeSide Villa", 45, 48, 15000000, 3500, 5); *root = insert_rtree(*root, p);
    p = create_property(3, "City Center Flat", 25, 20, 8000000, 1500, 2); *root = insert_rtree(*root, p);
    p = create_property(4, "Budget Studio", 12, 14, 1200000, 450, 1); *root = insert_rtree(*root, p);
    p = create_property(5, "Countryside House", 80, 20, 6000000, 2100, 4); *root = insert_rtree(*root, p);
    p = create_property(6, "Riverside Condo", 20, 22, 9000000, 1800, 3); *root = insert_rtree(*root, p);
    p = create_property(7, "Hilltop Cottage", 70, 70, 7000000, 1600, 3); *root = insert_rtree(*root, p);
    p = create_property(8, "Suburb Bungalow", 15, 60, 6500000, 1900, 4); *root = insert_rtree(*root, p);
}

void print_all_properties() {
    printf("All properties in store (count=%d):\n", prop_store_count);
    for (int i=0;i<prop_store_count;i++) print_property(&prop_store[i]);
}

void sort_and_print_results(ResultList* res) {
    if (res->size == 0) { printf("No results\n"); return; }
    printf("Sort by: 1) Price asc  2) Price desc  3) Area desc  4) Bedrooms desc\nChoice: ");
    int ch; if (scanf("%d", &ch)!=1) { while(getchar()!='\n'); return; }
    Property* arr[res->size];
    for (int i=0;i<res->size;i++) arr[i] = res->items[i];
    if (ch==1) qsort(arr, res->size, sizeof(Property*), cmp_price_asc);
    else if (ch==2) qsort(arr, res->size, sizeof(Property*), cmp_price_desc);
    else if (ch==3) qsort(arr, res->size, sizeof(Property*), cmp_area_desc);
    else if (ch==4) qsort(arr, res->size, sizeof(Property*), cmp_bedrooms_desc);
    else { printf("Invalid choice\n"); return; }
    printf("Sorted results:\n");
    for (int i=0;i<res->size;i++) print_property(arr[i]);
}

/* CLI main */
int main() {
    RTreeNode* root = NULL;
    seed_demo(&root);

    while (1) {
        printf("\nReal Estate R-tree Demo\n");
        printf("1) Insert property\n");
        printf("2) Range search (rect)\n");
        printf("3) Nearest neighbor\n");
        printf("4) Delete property (by ID)\n");
        printf("5) Print all properties (store)\n");
        printf("6) Print R-tree root MBR\n");
        printf("0) Exit\n");
        printf("Choice: ");
        int choice;
        if (scanf("%d", &choice)!=1) { printf("Invalid input\n"); break; }
        if (choice==0) break;
        if (choice==1) {
            int id; char title[64]; double x,y,price,area; int bed;
            printf("Enter id title x y price area bedrooms: ");
            // read title as single word for simplicity
            if (scanf("%d %63s %lf %lf %lf %lf %d", &id, title, &x, &y, &price, &area, &bed) != 7) {
                printf("Invalid input\n"); while(getchar()!='\n'); continue;
            }
            Property* p = create_property(id, title, x, y, price, area, bed);
            if (!p) { printf("Store full\n"); continue; }
            root = insert_rtree(root, p);
            printf("Inserted property:\n"); print_property(p);
        } else if (choice==2) {
            double xmin,ymin,xmax,ymax;
            printf("Enter range xmin ymin xmax ymax: ");
            if (scanf("%lf %lf %lf %lf", &xmin, &ymin, &xmax, &ymax) != 4) { printf("Invalid\n"); while(getchar()!='\n'); continue;}
            BoundingBox range = {xmin,ymin,xmax,ymax};
            ResultList res; init_result_list(&res);
            range_search_rtree(root, &range, &res);
            printf("Found %d results\n", res.size);
            for (int i=0;i<res.size;i++) print_property(res.items[i]);
            if (res.size>0) sort_and_print_results(&res);
        } else if (choice==3) {
            double qx,qy;
            printf("Enter query x y: ");
            if (scanf("%lf %lf", &qx, &qy) != 2) { printf("Invalid\n"); while(getchar()!='\n'); continue; }
            Property* best = NULL; double bestD = 1e300;
            nearest_neighbor_rtree(root, qx, qy, &best, &bestD);
            if (best) {
                printf("Nearest property (distance %.4f):\n", bestD);
                print_property(best);
            } else printf("No properties in tree.\n");
        } else if (choice==4) {
            int id; printf("Enter property ID to delete: "); if (scanf("%d",&id)!=1) { while(getchar()!='\n'); continue; }
            root = delete_rtree(root, id);
            printf("Delete attempted. (See message if not found.)\n");
        } else if (choice==5) {
            print_all_properties();
        } else if (choice==6) {
            if (root==NULL) printf("R-tree is empty\n");
            else {
                printf("Root MBR: x_min=%.2f y_min=%.2f x_max=%.2f y_max=%.2f, is_leaf=%d, count=%d\n",
                       root->mbr.x_min, root->mbr.y_min, root->mbr.x_max, root->mbr.y_max, root->is_leaf, root->count);
            }
        } else {
            printf("Unknown choice\n");
        }
    }

    printf("Exiting. Goodbye!\n");
    return 0;
}
