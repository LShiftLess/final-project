# Final Project Report: Store Inventory and Multi-Batch Pricing System

## 0. Basic Information

| Item | Content |
| --- | --- |
| Name | 謝旻縣 |
| Student ID | 115550121 |
| GitHub repo URL | <https://github.com/LShiftLess/final-project> |
| Development environment | Windows 11, VS Code, gcc.exe (Rev5, Built by MSYS2 project) 16.1.0, GNU Make 4.4.1 |
| Did you use AI? | Yes |

## 1. Program Structure

| File | Job | Main functions / contents |
| --- | --- | --- |
| `main.c` | CLI 命令讀取、指令字串剖析與調度，並於結束時負責資源清理 | `main()`: 主迴圈透過 `fgets()` 讀取標準輸入、`sscanf()` 提取指令與參數，分派給 `store.c` 的 API，遇 `QUIT` 呼叫 `store_free()` 並回傳 0。 |
| `store.c` | 核心商業邏輯實作：商品、批次、購物車鏈結串列管理、結帳計算、促銷與贈品演算法、檔案存取及記憶體清理 | `store_init()`, `store_free()`, `cmd_import()`, `cmd_price()`, `cmd_promo()`, `cmd_cart()`, `cmd_add()`, `cmd_checkout()`, `cmd_query()`, `cmd_report()`, `cmd_save()`, `cmd_load()` 等。 |
| `store.h` | 系統公開介面宣告，定義模組生命週期與命令函式原型 | 宣告 `store_init()`、`store_free()` 及所有 `cmd_*()` 函式；隱藏內部 struct 實作以達成完全封裝。 |

程式主迴圈位於 `main.c: main()` 中，透過 `while (fgets(line, sizeof(line), stdin))` 每次讀取一行命令。隨後利用 `sscanf(line, "%31s", cmd)` 解析命令關鍵字，例如若讀到 `ADD` 指令，則進一步以 `sscanf(line, "%*s %31s %31s %d", cid, pid, &qty)` 擷取購物車 ID、商品 ID 與加入數量，並呼叫 `store.c: cmd_add(cid, pid, qty)` 執行購物車更新與驗證；若遇到 `QUIT` 則輸出 `BYE`，跳出迴圈呼叫 `store.c: store_free()` 釋放所有動態記憶體後安全回傳 0。

## 2. Data Structures

```c
typedef struct Batch {
    int batch_id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char id[32];
    char name[64];
    int price; /* -1 表示尚未定價 */
    Batch *batches_head;
    Batch *batches_tail;
    struct Product *next;
} Product;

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

typedef struct Promo {
    int active;
    char pid_a[32];
    int req_n;
    char pid_b[32];
    int pct_p;
} Promo;
```

主要結構欄位說明：
- `Product.price`：初始為 `-1` 代表未定價（查詢時輸出 `price=none`），設定價格後為正整數。
- `Product.batches_head` 與 `batches_tail`：雙指標佇列，用以維護各商品批次之先進先出（FIFO）順序，提供 $O(1)$ 尾端批次追加與 $O(1)$ 頭端批次扣除。
- `CartItem.qty`：累計購買數量，同一商品多次執行 `ADD` 會直接累加此欄位，不重複建立節點。

資料結構關聯圖如下：

```text
[products_head]
       |
       v
+--------------+     +--------------+
| Product P001 | --> | Product P002 | --> NULL
| price: 300   |     | price: 250   |
| head | tail  |     | head | tail  |
+---+------+---+     +---+------+---+
    |      |             |      |
    |      +--------+    v      v
    v               |  [Batch #3] --> NULL
+------------+      |
|  Batch #1  |      |
| qty: 2     |      |
| cost: 100  |      |
+-----+------+      |
      | next        |
      v             |
+------------+ <----+
|  Batch #2  |
| qty: 4     |
| cost: 120  |
+-----+------+
      | next
      +--> NULL


[carts_head]
       |
       v
+--------------+     +--------------+
| Cart C1      | --> | Cart C2      | --> NULL
| items_head   |     | items_head   |
+-------+------+     +-------+------+
        |                    |
        v                    v
+--------------+     +--------------+
| CartItem     |     | CartItem     |
| pid: P001    |     | pid: P002    |
| qty: 3       |     | qty: 1       |
+-------+------+     +-------+------+
        | next               | next
        v                    +--> NULL
+--------------+
| CartItem     |
| pid: P002    |
| qty: 1       |
+-------+------+
        | next
        +--> NULL
```

- **批次 FIFO 維護方式**：在 `store.c: add_batch_to_product()` 中，新進貨或讀取的批次一律附加於 `batches_tail->next`，並將 `batches_tail` 更新為該新批次；結帳與發放贈品時，一律自 `batches_head`（最舊批次）開始扣減，確保嚴格的先進先出順序。
- **批次釋放與結束釋放**：
  - **即時釋放**：在結帳扣除庫存（`store.c: cmd_checkout()` Stage 3）或發放贈品（Stage 4）時，一旦批次的剩餘數量歸零（`b->qty == 0`），立即自串列解除連結並呼叫 `free(b)`。若該批次為該商品最後一個批次，則將 `batches_tail` 即時重設為 `NULL`（遵循 Appendix B），避免產生懸置指標（dangling pointer）。
  - **QUIT 釋放全部**：`main.c` 遇到 `QUIT` 時呼叫 `store.c: store_free()`，其內部依序呼叫 `free_all_carts()`（遍歷釋放所有購物車與購物車項目）與 `free_all_products()`（遍歷釋放所有商品及其所有剩餘批次），確保結束時無任何記憶體洩漏。

## 3. Key Logic

### 3.1 IMPORT

- **字串拆解與空格保留**：在 `store.c: cmd_import()` 中，使用 `fgets()` 讀取一整行並去除結尾 `\r` 與 `\n`。接著利用 `strstr(line, "###")`、`strstr(line, "@@@")` 及 `strstr(line, "&&&")` 找到三個分隔標籤，將其起始字元置換為 `'\0'` 截斷字串，精準取得 `pid`（標籤一之前）、`name`（標籤一至標籤二之間）、`qty`（標籤二至標籤三之間）與 `unit_cost`（標籤三之後）。此切片方式不依賴空白字符分割，能百分之百保留商品名稱內部、前綴與後綴的所有空格。
- **批次編號指派與已存在商品**：系統全域維護 `next_batch_id`（初始為 1），每次匯入新批次時指派當前 `next_batch_id++`。若 `find_product(pid)` 找到該商品已存在，則直接將新批次附加至其 `batches_tail`，商品原有名稱與定價維持不變；若為新商品，則呼叫 `create_product()`（初始價格為 -1）並以 `insert_product_sorted()` 依 ASCII 順序插入商品串列，再附加該批次。

### 3.2 CHECKOUT

- **失敗時狀態不變性**：在 `store.c: cmd_checkout()` 的 Stage 1 預檢階段，先依商品 ID 遞增順序遍歷購物車所有商品。每件商品「先檢核是否有定價（`p->price != -1`），後檢核各批次總庫存是否滿足購物車數量（`stock >= it->qty`）」。一旦發現錯誤立即輸出 `ERR NO_PRICE` 或 `ERR INSUFFICIENT <pid>`，呼叫 `close_and_free_cart(cid)` 關閉購物車並立即 `return`，確保庫存數量與財務累計金額（REVENUE、COGS、GIFTCOST）完全不被修改。
- **跨批次 FIFO 扣庫存**：Stage 3 遍歷購物車購買項目，以 `while (needed > 0)` 迴圈自 `p->batches_head` 開始扣庫存。每次扣除 `take = min(b->qty, needed)`，銷貨成本累加 `take * b->unit_cost`，`b->qty -= take` 且 `needed -= take`。當 `b->qty == 0` 時，立即將 `p->batches_head = b->next`，若頭指標變為空則將 `p->batches_tail = NULL`，隨後呼叫 `free(b)`。
- **贈品挑選機制**：Stage 4 計算贈品總數 `gift_count = TOTAL / 1000`。以 `for (int g = 0; g < gift_count; ++g)` 逐次挑選贈品，每次挑選皆**動態重新遍歷**所有商品，篩選出 `p->price != -1 && p->batches_head != NULL` 者，計算評分指標 `metric = p->price - p->batches_head->unit_cost`。尋找 `metric` 最小之商品；若同分則比較商品 ID（`strcmp(p->id, best_p->id) < 0`）取 ASCII 較小者。選定後自該商品之 `batches_head` 扣除 1 單位庫存（若批次耗盡亦立即 `free(b)`），並將單位成本計入 `gift_cost`。若無任何合格商品可選則提早中止迴圈，並依短缺數量印出 `GIFT_SHORT`。

### 3.3 SAVE and LOAD

- **SAVE 格式輸出**：`store.c: cmd_save()` 依規格書順序寫入 5 個區段（`NEXT_BATCH`、`PRODUCTS`、`PROMO`、`TOTALS`、`BATCHES`）。商品與批次皆依商品 ID 之 ASCII 遞增順序遍歷寫入，批次保留各商品原始 FIFO 順序，僅輸出剩餘數量大於 0 之批次。
- **LOAD 重建串列與維持順序**：`store.c: cmd_load()` 在開啟檔案成功後，先呼叫 `free_all_carts()` 關閉所有購物車，並呼叫 `free_all_products()` 釋放現有商品與批次。讀取商品時，依儲存順序插入，重設 `price` 與完整 `name`。讀取批次時，依序讀取 `pid, batch_id, qty, unit_cost`，呼叫 `add_batch_to_product()` 附加至商品尾端，精確還原原本的批次編號與 FIFO 順序。最後更新 `next_batch_id` 以供後續匯入繼續使用。
- **讀取含空格商品名稱**：在讀取商品之 ID 與 price 後，透過迴圈讀取並消耗該行結尾的換行字元（`while ((c = fgetc(fp)) != '\n' && c != EOF);`），下一行名稱使用 `read_line_stripped()` 以 `fgets()` 整行讀入，僅剔除結尾的 `\r` 與 `\n`，完整保留名稱內所有的前後空格。

### 3.4 Error Handling

- **錯誤偵測位置**：
  - `ERR NO_CART`：在 `store.c: cmd_add()` 與 `cmd_checkout()` 開頭透過 `find_cart(cid)` 偵測。
  - `ERR NO_PRODUCT`：在 `store.c: cmd_price()`、`cmd_add()`、`cmd_query()`、`cmd_checkout()` 透過 `find_product(pid)` 偵測。
  - `ERR NO_PRICE`：在 `store.c: cmd_checkout()` Stage 1 預檢中，對各項目檢查 `p->price == -1` 時偵測。
  - `ERR INSUFFICIENT <pid>`：在 `store.c: cmd_checkout()` Stage 1 預檢中，確認商品有價格後檢查總庫存 `it->qty` 時偵測。
  - `ERR FILE_OPEN`：在 `store.c: cmd_import()`、`cmd_save()`、`cmd_load()` 執行 `fopen()` 失敗回傳 `NULL` 時偵測。
- **ADD 雙重錯誤優先級**：在 `store.c: cmd_add()` 中，程式邏輯**先查詢購物車，後查詢商品**：
  ```c
  Cart *c = find_cart(cid);
  if (!c) {
      printf("ERR NO_CART\n");
      return;
  }
  Product *p = find_product(pid);
  if (!p) {
      printf("ERR NO_PRODUCT\n");
      return;
  }
  ```
  因此當購物車不存在且商品亦不存在時，優先檢核購物車並確定印出 `ERR NO_CART`。
- **LOAD 失敗資料不變性**：在 `store.c: cmd_load()` 開頭先執行 `fopen(filename, "r")`，若失敗（`!fp`）則直接印出 `ERR FILE_OPEN` 並立即 `return`；唯有在檔案成功開啟後，才呼叫 `free_all_carts()` 與 `free_all_products()` 清除現有狀態，保證開檔失敗時原資料完整不變。

## 4. Testing

```text
Program: C:\Workspace\LShiftLess\final-project\inventory.exe
Tests:   C:\Workspace\LShiftLess\final-project\tests

PASS P01
PASS P02
PASS P03
PASS P04
PASS P05
PASS P06
PASS P07
PASS P08
PASS P09
PASS P10
PASS P11

Result: 11 of 11 tests passed.
```

| # | What it checks | Result |
| --- | --- | --- |
| 11 | 確認商品名稱為純空格時，程式是否能順利運行。 | Pass |

Known issues: None known.

## 5. Problems and Fixes

### Problem 1: 商品名稱內含空格在 IMPORT 與 LOAD 時截斷

- **Problem:** 若商品名稱包含前綴或後綴空格，或是純空格（例如 `P001###  Coffee Beans  @@@2&&&100`），讀取後空格被省略或欄位解析錯位。
- **Cause:** 使用 `scanf` 或一般字串拆詞預設以空白字元為分隔符，會自動跳過前導空白並截斷單詞。
- **Fix:** 在 `store.c: cmd_import()` 改用 `strstr` 搜尋特徵標籤 `###`、`@@@`、`&&&` 進行指標切片；在 `store.c: cmd_load()` 改用自訂 `read_line_stripped()` 整行讀取並精準去換行。

### Problem 2: 單筆結帳多贈品時批次成本未動態更新

- **Problem:** 當結帳金額滿數千元獲得多個贈品時，若同一商品被選為贈品多次，其扣除前一批次後成本未更新，導致後續贈品選取評分失真。
- **Cause:** 若在贈品迴圈外預先快取商品最舊批次成本，無法反映取用贈品後頭部批次消耗與遞移的狀態。
- **Fix:** 在 `store.c: cmd_checkout()` Stage 4 將商品評估放入贈品迴圈內部，每發放一份贈品即重新取得各商品最新的頭部批次成本進行比對。

### Problem 3: 批次節點歸零釋放後出現 Dangling Pointer

- **Problem:** 當商品之最後一個批次庫存被扣減為 0 並呼叫 `free(b)` 後，下次再匯入該商品時發生記憶體區段錯誤（Segmentation Fault）。
- **Cause:** 串列清空後 `p->batches_head` 已為 `NULL`，但 `p->batches_tail` 仍指向已被釋放的記憶體位址，造成下次附加節點時寫入野指標。
- **Fix:** 依 Appendix B 範例，在 `store.c: cmd_checkout()` 扣除批次時，若 `p->batches_head == NULL`，立即將 `p->batches_tail = NULL`，確保佇列完全復位。

## 6. AI Usage

| Item | Content |
| --- | --- |
| AI tools used | Google Antigravity (Gemini 3.8 Flash) |
| Overall amount | 約佔整體開發 50% 之輔助，主要用於規格書邊界條件梳理、介面原型架構建議、字串切片及鏈結串列邏輯諮詢、以及設計客製化邊界測試案例。 |

| # | What you used it for | What you adopted, changed or rejected | How you verified it |
| --- | --- | --- | --- |
| 1 | 規格書需求拆解與 `store.h` / `store.c` 模組介面規劃 | 採納了將內部 struct 完全隱藏於 `store.c` 僅暴露命令函式的建議，落實模組封裝。 | 檢查 `store.h` 無多餘 struct 宣告，以 `gcc -std=c11 -Wall -Wextra` 編譯確認無標頭衝突與警告。 |
| 2 | `IMPORT` 標籤字串剖析與空格保留邏輯 | 採納以 `fgets()` 整行讀取後用 `strstr()` 搜尋 `###`、`@@@`、`&&&` 進行原地置換 `\0` 之切片演算法，放棄 `fscanf`。 | 撰寫包含前後空格與純空格名稱之測資進行匯入與輸出比對驗證。 |
| 3 | `LOAD` 逐行讀取檔案並正確表劉空格之邏輯 | AI 推薦採用自訂 `read_line_stripped()` 函式，以 `fgets()` 整行讀取後，用迴圈尋找換行符號並替除；而我把最後迴圈部分簡潔地改以 `strcspn` 函式實現 | 透過 10 筆公開測資進行驗證。 |
