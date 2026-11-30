#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "store.h"

typedef struct Batch {
    int batch_id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char id[32];
    char name[64];
    /** `-1` if no price set */
    int price;
    Batch *batches_head;
    Batch *batches_tail;
    struct Product *next;
} Product;

typedef struct Promo {
    int active;
    char pid_a[32];
    int req_n;
    char pid_b[32];
    int pct_p;
} Promo;

typedef struct CartItem {
    char pid[32];
    int qty;
    struct CartItem *next;
} CartItem;

typedef struct Cart {
    char cid[32];
    CartItem *items_head;
    struct Cart *next;
} Cart;

typedef struct GiftRecord {
    char pid[32];
    int unit_cost;
    struct GiftRecord *next;
} GiftRecord;

static int next_batch_id = 1;
static Product *products_head = NULL;
static Cart *carts_head = NULL;
static Promo promo = { 0, "", 0, "", 0 };
static int accumulated_revenue = 0;
/** Cost of Goods Sold */
static int accumulated_cogs = 0;
static int accumulated_gift_cost = 0;

/**
 * Helper: find product by ID
 */
static Product *find_product(const char *pid) {
    for (Product *p = products_head; p != NULL; p = p->next) {
        if (strcmp(p->id, pid) == 0) {
            return p;
        }
    }
    return NULL;
}

/**
 * Helper: insert product in ascending product ID order
 */
static void insert_product_sorted(Product *p) {
    if (products_head == NULL || strcmp(p->id, products_head->id) < 0) {
        p->next = products_head;
        products_head = p;
        return;
    }
    Product *curr = products_head;
    while (curr->next != NULL && strcmp(curr->next->id, p->id) < 0) {
        curr = curr->next;
    }
    p->next = curr->next;
    curr->next = p;
}

/**
 * Helper: create a new product node
 */
static Product *create_product(const char *pid, const char *name, int price) {
    Product *p = (Product *)malloc(sizeof(Product));
    if (!p) {
        exit(1);
    }
    strncpy(p->id, pid, sizeof(p->id) - 1);
    p->id[sizeof(p->id) - 1] = '\0';
    strncpy(p->name, name, sizeof(p->name) - 1);
    p->name[sizeof(p->name) - 1] = '\0';
    p->price = price;
    p->batches_head = NULL;
    p->batches_tail = NULL;
    p->next = NULL;
    return p;
}

/**
 * Helper: append a batch to a product's batch list
 */
static void add_batch_to_product(Product *p, int batch_id, int qty, int unit_cost) {
    Batch *b = (Batch *)malloc(sizeof(Batch));
    if (!b) {
        exit(1);
    }
    b->batch_id = batch_id;
    b->qty = qty;
    b->unit_cost = unit_cost;
    b->next = NULL;
    if (p->batches_tail == NULL) {
        p->batches_head = b;
    }
    else {
        p->batches_tail->next = b;
    }
    p->batches_tail = b;
}

/**
 * Helper: free all batches of a product
 */
static void free_all_batches(Product *p) {
    Batch *b = p->batches_head;
    while (b != NULL) {
        Batch *next = b->next;
        free(b);
        b = next;
    }
    p->batches_head = NULL;
    p->batches_tail = NULL;
}

/**
 * Helper: free all products and their batches
 */
static void free_all_products(void) {
    Product *p = products_head;
    while (p != NULL) {
        Product *next = p->next;
        free_all_batches(p);
        free(p);
        p = next;
    }
    products_head = NULL;
}

/**
 * Helper: find cart by ID
 */
static Cart *find_cart(const char *cid) {
    for (Cart *c = carts_head; c != NULL; c = c->next) {
        if (strcmp(c->cid, cid) == 0) {
            return c;
        }
    }
    return NULL;
}

/**
 * Helper: free all items in a cart
 */
static void free_cart_items(Cart *c) {
    CartItem *it = c->items_head;
    while (it != NULL) {
        CartItem *next = it->next;
        free(it);
        it = next;
    }
    c->items_head = NULL;
}

/**
 * Helper: close and free a specific cart
 */
static void close_and_free_cart(const char *cid) {
    Cart *prev = NULL;
    Cart *curr = carts_head;
    while (curr != NULL && strcmp(curr->cid, cid) != 0) {
        prev = curr;
        curr = curr->next;
    }
    if (curr == NULL) {
        return;
    }
    if (prev == NULL) {
        carts_head = curr->next;
    }
    else {
        prev->next = curr->next;
    }
    free_cart_items(curr);
    free(curr);
}

/* Helper: free all carts */
static void free_all_carts(void) {
    Cart *c = carts_head;
    while (c != NULL) {
        Cart *next = c->next;
        free_cart_items(c);
        free(c);
        c = next;
    }
    carts_head = NULL;
}

/**
 * Helper: get or create cart item sorted by product ID
 */
static CartItem *get_or_create_cart_item(Cart *c, const char *pid) {
    for (CartItem *it = c->items_head; it != NULL; it = it->next) {
        if (strcmp(it->pid, pid) == 0) {
            return it;
        }
    }
    CartItem *item = (CartItem *)malloc(sizeof(CartItem));
    if (!item) {
        exit(1);
    }
    strncpy(item->pid, pid, sizeof(item->pid) - 1);
    item->pid[sizeof(item->pid) - 1] = '\0';
    item->qty = 0;
    item->next = NULL;

    if (c->items_head == NULL || strcmp(item->pid, c->items_head->pid) < 0) {
        item->next = c->items_head;
        c->items_head = item;
    }
    else {
        CartItem *curr = c->items_head;
        while (curr->next != NULL && strcmp(curr->next->pid, item->pid) < 0) {
            curr = curr->next;
        }
        item->next = curr->next;
        curr->next = item;
    }
    return item;
}

/**
 * Initialize the store system
 */
void store_init(void) {
    next_batch_id = 1;
    products_head = NULL;
    carts_head = NULL;
    promo.active = 0;
    promo.pid_a[0] = '\0';
    promo.req_n = 0;
    promo.pid_b[0] = '\0';
    promo.pct_p = 0;
    accumulated_revenue = 0;
    accumulated_cogs = 0;
    accumulated_gift_cost = 0;
}

/**
 * Free all dynamic memory allocated by the store
 */
void store_free(void) {
    free_all_carts();
    free_all_products();
}

/**
 * Command: IMPORT <file>
 */
void cmd_import(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf(ERR_FILE_OPEN);
        return;
    }

    int batches_imported = 0;
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        line[strcspn(line, "\r\n")] = '\0';
        if (len == 0) {
            continue;
        }

        char *sep1 = strstr(line, "###");
        char *sep2 = strstr(line, "@@@");
        char *sep3 = strstr(line, "&&&");
        if (!sep1 || !sep2 || !sep3 || !(sep1 < sep2 && sep2 < sep3)) {
            continue;
        }

        *sep1 = '\0';
        *sep2 = '\0';
        *sep3 = '\0';

        char *pid = line;
        char *name = sep1 + 3;
        int qty = atoi(sep2 + 3);
        int unit_cost = atoi(sep3 + 3);

        Product *p = find_product(pid);
        if (!p) {
            p = create_product(pid, name, -1);
            insert_product_sorted(p);
        }
        add_batch_to_product(p, next_batch_id++, qty, unit_cost);
        batches_imported++;
    }

    fclose(fp);
    printf("OK IMPORT %d\n", batches_imported);
}

/**
 * Command: PRICE <pid> <price>
 */
void cmd_price(const char *pid, int price) {
    Product *p = find_product(pid);
    if (!p) {
        printf(ERR_NO_PRODUCT);
        return;
    }
    p->price = price;
    printf("OK PRICE %s %d\n", pid, price);
}

/**
 * Command: PROMO <A> <N> <B> <P>
 */
void cmd_promo(const char *pid_a, int n, const char *pid_b, int p) {
    promo.active = 1;
    strncpy(promo.pid_a, pid_a, sizeof(promo.pid_a) - 1);
    promo.pid_a[sizeof(promo.pid_a) - 1] = '\0';
    promo.req_n = n;
    strncpy(promo.pid_b, pid_b, sizeof(promo.pid_b) - 1);
    promo.pid_b[sizeof(promo.pid_b) - 1] = '\0';
    promo.pct_p = p;
    printf("OK PROMO\n");
}

/**
 * Command: CART <cid>
 */
void cmd_cart(const char *cid) {
    Cart *c = (Cart *)malloc(sizeof(Cart));
    if (!c) {
        exit(1);
    }
    strncpy(c->cid, cid, sizeof(c->cid) - 1);
    c->cid[sizeof(c->cid) - 1] = '\0';
    c->items_head = NULL;
    c->next = NULL;

    if (carts_head == NULL) {
        carts_head = c;
    }
    else {
        Cart *curr = carts_head;
        while (curr->next != NULL) {
            curr = curr->next;
        }
        curr->next = c;
    }
    printf("OK CART %s\n", cid);
}

/**
 * Command: ADD <cid> <pid> <qty>
 */
void cmd_add(const char *cid, const char *pid, int qty) {
    Cart *c = find_cart(cid);
    if (!c) {
        printf(ERR_NO_CART);
        return;
    }
    Product *p = find_product(pid);
    if (!p) {
        printf(ERR_NO_PRODUCT);
        return;
    }
    CartItem *it = get_or_create_cart_item(c, pid);
    it->qty += qty;
    printf("OK ADD %s %s %d\n", cid, pid, it->qty);
}

/**
 * Command: CHECKOUT <cid>
 */
void cmd_checkout(const char *cid) {
    Cart *c = find_cart(cid);
    if (!c) {
        printf(ERR_NO_CART);
        return;
    }

    // Stage 1. Check price and stock availability
    for (CartItem *it = c->items_head; it != NULL; it = it->next) {
        Product *p = find_product(it->pid);
        if (p == NULL) {
            printf(ERR_NO_PRODUCT);
            close_and_free_cart(cid);
            return;
        }
        else if (p->price == -1) {
            printf(ERR_NO_PRICE);
            close_and_free_cart(cid);
            return;
        }
        int stock = 0;
        for (Batch *b = p->batches_head; b != NULL; b = b->next) {
            stock += b->qty;
        }
        if (stock < it->qty) {
            printf("ERR INSUFFICIENT %s\n", p->id);
            close_and_free_cart(cid);
            return;
        }
    }

    // Stage 2. Calculate price
    // - Prepare Promotion
    int promo_applies = 0;
    if (promo.active) {
        for (CartItem *it = c->items_head; it != NULL; it = it->next) {
            if (strcmp(it->pid, promo.pid_a) == 0 && it->qty >= promo.req_n) {
                promo_applies = 1;
                break;
            }
        }
    }

    // - Subtotal and total
    int TOTAL = 0;
    printf("RECEIPT %s\n", cid);
    for (CartItem *it = c->items_head; it != NULL; it = it->next) {
        Product *p = find_product(it->pid);
        int P = 100;
        int is_discounted = 0;
        if (promo_applies && strcmp(it->pid, promo.pid_b) == 0) {
            P = promo.pct_p;
            is_discounted = 1;
        }
        int subtotal = (int)(((long long)p->price * it->qty * P + 50) / 100);
        TOTAL += subtotal;
        if (is_discounted) {
            printf("  %s x%d @%d *%d%% = %d\n", it->pid, it->qty, p->price, P, subtotal);
        }
        else {
            printf("  %s x%d @%d = %d\n", it->pid, it->qty, p->price, subtotal);
        }
    }
    printf("TOTAL %d\n", TOTAL);

    // Stage 3. Take stock (FIFO)
    int COST = 0;
    for (CartItem *it = c->items_head; it != NULL; it = it->next) {
        Product *p = find_product(it->pid);
        int needed = it->qty;
        while (needed > 0) {
            Batch *b = p->batches_head;
            int take = (b->qty <= needed) ? b->qty : needed;
            COST += take * b->unit_cost;
            b->qty -= take;
            needed -= take;
            if (b->qty == 0) {
                p->batches_head = b->next;
                if (p->batches_head == NULL) {
                    p->batches_tail = NULL;
                }
                free(b);
            }
        }
    }
    printf("COST %d\n", COST);

    // Stage 4. Gifts
    int gift_count = TOTAL / 1000;
    int gifts_given = 0;
    int gift_cost = 0;
    GiftRecord *gift_head = NULL;
    GiftRecord *gift_tail = NULL;

    for (int g = 0; g < gift_count; ++g) {
        Product *best_p = NULL;
        int best_metric = INT_MAX;
        for (Product *p = products_head; p != NULL; p = p->next) {
            if (p->price != -1 && p->batches_head != NULL) {
                int metric = p->price - p->batches_head->unit_cost;
                if (best_p == NULL || metric < best_metric ||
                    (metric == best_metric && strcmp(p->id, best_p->id) < 0)) {
                    best_p = p;
                    best_metric = metric;
                }
            }
        }

        if (best_p == NULL) {
            break;
        }

        Batch *b = best_p->batches_head;
        int ucost = b->unit_cost;
        gift_cost += ucost;
        b->qty -= 1;

        GiftRecord *gr = (GiftRecord *)malloc(sizeof(GiftRecord));
        if (!gr) {
            exit(1);
        }
        strncpy(gr->pid, best_p->id, sizeof(gr->pid) - 1);
        gr->pid[sizeof(gr->pid) - 1] = '\0';
        gr->unit_cost = ucost;
        gr->next = NULL;
        if (!gift_tail) {
            gift_head = gift_tail = gr;
        }
        else {
            gift_tail->next = gr;
            gift_tail = gr;
        }
        gifts_given++;

        if (b->qty == 0) {
            best_p->batches_head = b->next;
            if (best_p->batches_head == NULL) {
                best_p->batches_tail = NULL;
            }
            free(b);
        }
    }

    if (gifts_given > 0) {
        for (GiftRecord *gr = gift_head; gr != NULL; gr = gr->next) {
            printf("GIFT %s @%d\n", gr->pid, gr->unit_cost);
        }
    }
    else {
        printf("GIFT none\n");
    }
    if (gifts_given < gift_count) {
        printf("GIFT_SHORT %d\n", gift_count - gifts_given);
    }

    while (gift_head != NULL) {
        GiftRecord *next_gr = gift_head->next;
        free(gift_head);
        gift_head = next_gr;
    }

    // Stage 5. Totals
    int profit = TOTAL - COST - gift_cost;
    printf("PROFIT %d\n", profit);
    accumulated_revenue += TOTAL;
    accumulated_cogs += COST;
    accumulated_gift_cost += gift_cost;

    close_and_free_cart(cid);
}

/**
 * Command: QUERY <pid>
 */
void cmd_query(const char *pid) {
    Product *p = find_product(pid);
    if (!p) {
        printf(ERR_NO_PRODUCT);
        return;
    }
    int stock = 0;
    for (Batch *b = p->batches_head; b != NULL; b = b->next) {
        stock += b->qty;
    }
    if (p->price == -1) {
        printf("QUERY %s %s price=none stock=%d\n", p->id, p->name, stock);
    }
    else {
        printf("QUERY %s %s price=%d stock=%d\n", p->id, p->name, p->price, stock);
    }
    if (stock > 0) {
        for (Batch *b = p->batches_head; b != NULL; b = b->next) {
            printf("  #%d qty=%d cost=%d\n", b->batch_id, b->qty, b->unit_cost);
        }
    }
}

/**
 * Command: REPORT
 */
void cmd_report(void) {
    printf("REPORT\n");
    for (Product *p = products_head; p != NULL; p = p->next) {
        int stock = 0;
        int value = 0;
        for (Batch *b = p->batches_head; b != NULL; b = b->next) {
            stock += b->qty;
            value += b->qty * b->unit_cost;
        }
        if (stock > 0) {
            printf("  %s stock=%d value=%d\n", p->id, stock, value);
        }
    }
    printf("REVENUE %d\n", accumulated_revenue);
    printf("COGS %d\n", accumulated_cogs);
    printf("GIFTCOST %d\n", accumulated_gift_cost);
    int profit = accumulated_revenue - accumulated_cogs - accumulated_gift_cost;
    printf("PROFIT %d\n", profit);
}

/**
 * Command: SAVE <file>
 */
void cmd_save(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        printf(ERR_FILE_OPEN);
        return;
    }

    fprintf(fp, "NEXT_BATCH %d\n", next_batch_id);

    int prod_count = 0;
    for (Product *p = products_head; p != NULL; p = p->next) {
        prod_count++;
    }
    fprintf(fp, "PRODUCTS %d\n", prod_count);
    for (Product *p = products_head; p != NULL; p = p->next) {
        fprintf(fp, "%s %d\n", p->id, p->price);
        fprintf(fp, "%s\n", p->name);
    }

    if (promo.active) {
        fprintf(fp, "PROMO 1\n");
        fprintf(fp, "%s %d %s %d\n", promo.pid_a, promo.req_n, promo.pid_b, promo.pct_p);
    }
    else {
        fprintf(fp, "PROMO 0\n");
    }

    fprintf(fp, "TOTALS %d %d %d\n", accumulated_revenue, accumulated_cogs, accumulated_gift_cost);

    int batch_count = 0;
    for (Product *p = products_head; p != NULL; p = p->next) {
        for (Batch *b = p->batches_head; b != NULL; b = b->next) {
            if (b->qty > 0) {
                batch_count++;
            }
        }
    }
    fprintf(fp, "BATCHES %d\n", batch_count);
    for (Product *p = products_head; p != NULL; p = p->next) {
        for (Batch *b = p->batches_head; b != NULL; b = b->next) {
            if (b->qty > 0) {
                fprintf(fp, "%s %d %d %d\n", p->id, b->batch_id, b->qty, b->unit_cost);
            }
        }
    }

    fclose(fp);
    printf("OK SAVE\n");
}

/**
 * Helper for loading: read a line stripped of trailing CRLF/LF
 */
static int read_line_stripped(FILE *fp, char *buf, size_t size) {
    if (!fgets(buf, (int)size, fp)) {
        return 0;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

/**
 * Command: LOAD <file>
 */
void cmd_load(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf(ERR_FILE_OPEN);
        return;
    }

    free_all_carts();
    free_all_products();
    promo.active = 0;
    promo.pid_a[0] = '\0';
    promo.req_n = 0;
    promo.pid_b[0] = '\0';
    promo.pct_p = 0;
    accumulated_revenue = 0;
    accumulated_cogs = 0;
    accumulated_gift_cost = 0;

    char line[256];
    if (read_line_stripped(fp, line, sizeof(line))) {
        sscanf(line, "NEXT_BATCH %d", &next_batch_id);
    }

    int prod_count = 0;
    if (read_line_stripped(fp, line, sizeof(line))) {
        sscanf(line, "PRODUCTS %d", &prod_count);
    }

    for (int i = 0; i < prod_count; ++i) {
        char pid[32];
        int price = -1;
        if (read_line_stripped(fp, line, sizeof(line))) {
            sscanf(line, "%31s %d", pid, &price);
        }
        char name[64];
        name[0] = '\0';
        read_line_stripped(fp, name, sizeof(name));

        Product *p = create_product(pid, name, price);
        insert_product_sorted(p);
    }

    int promo_count = 0;
    if (read_line_stripped(fp, line, sizeof(line))) {
        sscanf(line, "PROMO %d", &promo_count);
    }
    if (promo_count == 1) {
        if (read_line_stripped(fp, line, sizeof(line))) {
            sscanf(line, "%31s %d %31s %d", promo.pid_a, &promo.req_n, promo.pid_b, &promo.pct_p);
            promo.active = 1;
        }
    }

    if (read_line_stripped(fp, line, sizeof(line))) {
        sscanf(line, "TOTALS %d %d %d", &accumulated_revenue, &accumulated_cogs, &accumulated_gift_cost);
    }

    int batch_count = 0;
    if (read_line_stripped(fp, line, sizeof(line))) {
        sscanf(line, "BATCHES %d", &batch_count);
    }
    for (int i = 0; i < batch_count; ++i) {
        if (read_line_stripped(fp, line, sizeof(line))) {
            char pid[32];
            int b_id, qty, unit_cost;
            if (sscanf(line, "%31s %d %d %d", pid, &b_id, &qty, &unit_cost) == 4) {
                Product *p = find_product(pid);
                if (p) {
                    add_batch_to_product(p, b_id, qty, unit_cost);
                }
            }
        }
    }

    fclose(fp);
    printf("OK LOAD\n");
}
