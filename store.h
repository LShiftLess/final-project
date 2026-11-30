#ifndef STORE_H
#define STORE_H

#define ERR_FILE_OPEN "ERR FILE_OPEN\n"
#define ERR_NO_PRODUCT "ERR NO_PRODUCT\n"
#define ERR_NO_CART "ERR NO_CART\n"
#define ERR_NO_PRICE "ERR NO_PRICE\n"

/**
 * Initialize the store system
 */
void store_init(void);

/**
 * Free all dynamic memory allocated by the store
 */
void store_free(void);

/* Command handlers */

void cmd_import(const char *filename);
void cmd_price(const char *pid, int price);
void cmd_promo(const char *pid_a, int n, const char *pid_b, int p);
void cmd_cart(const char *cid);
void cmd_add(const char *cid, const char *pid, int qty);
void cmd_checkout(const char *cid);
void cmd_query(const char *pid);
void cmd_report(void);
void cmd_save(const char *filename);
void cmd_load(const char *filename);

#endif
