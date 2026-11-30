#include <stdio.h>
#include <string.h>
#include "store.h"

int main(void) {
    store_init();

    char line[256];
    while (fgets(line, sizeof(line), stdin)) {
        char cmd[32];
        if (sscanf(line, "%31s", cmd) != 1) {
            continue;
        }

        if (strcmp(cmd, "IMPORT") == 0) {
            char filename[128];
            if (sscanf(line, "%*s %127s", filename) == 1) {
                cmd_import(filename);
            }
        } else if (strcmp(cmd, "PRICE") == 0) {
            char pid[32];
            int price;
            if (sscanf(line, "%*s %31s %d", pid, &price) == 2) {
                cmd_price(pid, price);
            }
        } else if (strcmp(cmd, "PROMO") == 0) {
            char pid_a[32], pid_b[32];
            int n, p;
            if (sscanf(line, "%*s %31s %d %31s %d", pid_a, &n, pid_b, &p) == 4) {
                cmd_promo(pid_a, n, pid_b, p);
            }
        } else if (strcmp(cmd, "CART") == 0) {
            char cid[32];
            if (sscanf(line, "%*s %31s", cid) == 1) {
                cmd_cart(cid);
            }
        } else if (strcmp(cmd, "ADD") == 0) {
            char cid[32], pid[32];
            int qty;
            if (sscanf(line, "%*s %31s %31s %d", cid, pid, &qty) == 3) {
                cmd_add(cid, pid, qty);
            }
        } else if (strcmp(cmd, "CHECKOUT") == 0) {
            char cid[32];
            if (sscanf(line, "%*s %31s", cid) == 1) {
                cmd_checkout(cid);
            }
        } else if (strcmp(cmd, "QUERY") == 0) {
            char pid[32];
            if (sscanf(line, "%*s %31s", pid) == 1) {
                cmd_query(pid);
            }
        } else if (strcmp(cmd, "REPORT") == 0) {
            cmd_report();
        } else if (strcmp(cmd, "SAVE") == 0) {
            char filename[128];
            if (sscanf(line, "%*s %127s", filename) == 1) {
                cmd_save(filename);
            }
        } else if (strcmp(cmd, "LOAD") == 0) {
            char filename[128];
            if (sscanf(line, "%*s %127s", filename) == 1) {
                cmd_load(filename);
            }
        } else if (strcmp(cmd, "QUIT") == 0) {
            printf("BYE\n");
            break;
        }
    }

    store_free();
    return 0;
}
