/*
 * Bank Transaction Processing — console UI (queue in queue_core.c).
 * Compile: gcc -std=c11 -Wall -Wextra -o bank_queue.exe bank_queue.c queue_core.c
 */

#include "queue_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void flush_line(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) { }
}

static int read_tx_type(void) {
    int choice;
    printf("Transaction type:\n");
    printf("  1 = Deposit\n");
    printf("  2 = Withdrawal\n");
    printf("  3 = Balance Inquiry\n");
    printf("Enter choice (1-3): ");
    if (scanf("%d", &choice) != 1) {
        flush_line();
        return -1;
    }
    flush_line();
    if (choice < 1 || choice > 3) {
        return -1;
    }
    return choice;
}

static void add_transaction_interactive(void) {
    Transaction t;
    memset(&t, 0, sizeof(t));

    if (!qc_is_empty()) {
        printf("\nA transaction is already pending. Use option 2 (Process) first.\n\n");
        return;
    }

    printf("\n--- Add transaction (enqueue) ---\n");
    printf("Customer name: ");
    if (fgets(t.customer_name, sizeof(t.customer_name), stdin) == NULL) {
        return;
    }
    size_t len = strlen(t.customer_name);
    if (len && t.customer_name[len - 1] == '\n') {
        t.customer_name[len - 1] = '\0';
    }

    printf("Account number: ");
    if (fgets(t.account_number, sizeof(t.account_number), stdin) == NULL) {
        return;
    }
    len = strlen(t.account_number);
    if (len && t.account_number[len - 1] == '\n') {
        t.account_number[len - 1] = '\0';
    }

    int ty = read_tx_type();
    if (ty < 0) {
        printf("Invalid transaction type.\n\n");
        return;
    }
    t.transaction_type = (TxType)ty;

    if (t.transaction_type == TX_BALANCE) {
        t.amount = 0.0;
    } else {
        printf("Amount: ");
        if (scanf("%lf", &t.amount) != 1) {
            flush_line();
            printf("Invalid amount.\n\n");
            return;
        }
        flush_line();
        if (t.amount < 0) {
            printf("Amount cannot be negative.\n\n");
            return;
        }
    }

    int r = qc_try_enqueue(&t);
    if (r == -2) {
        printf("\n>>> Queue is FULL.\n\n");
        return;
    }
    if (r == -1) {
        printf("\nA transaction is already pending. Use option 2 (Process) first.\n\n");
        return;
    }
    printf("\ntransaction added to queue\n\n");
}

static void dequeue(void) {
    Transaction t;
    if (qc_try_dequeue(&t) != 0) {
        printf("\n>>> Queue is EMPTY. No transaction to process.\n\n");
        return;
    }
    printf("\nprocessed transaction for %s\n", t.customer_name);
    printf("  (Account: %s | %s | Amount: %.2f | Remaining in queue: %d)\n\n",
           t.account_number, qc_tx_type_str(t.transaction_type), t.amount,
           qc_pending_count());
}

static void display_queue(void) {
    printf("\n========== PENDING TRANSACTIONS (queue order) ==========\n");
    if (qc_is_empty()) {
        printf("  (none)\n");
    } else {
        int n = qc_pending_count();
        for (int i = 0; i < n; i++) {
            Transaction t;
            qc_get_pending(i, &t);
            printf("  #%d  %s | Acct: %s | %s | Amount: %.2f\n",
                   i + 1, t.customer_name, t.account_number,
                   qc_tx_type_str(t.transaction_type), t.amount);
        }
    }
    printf("========================================================\n");
    printf("Queue status: %d / %d pending | Full: %s | Empty: %s\n\n",
           qc_pending_count(), QC_MAX_QUEUE,
           qc_is_full() ? "yes" : "no",
           qc_is_empty() ? "yes" : "no");
}

static void display_processed(void) {
    printf("\n========== PROCESSED TRANSACTIONS ==========\n");
    int n = qc_processed_count();
    if (n == 0) {
        printf("  (none yet)\n");
    } else {
        for (int i = 0; i < n; i++) {
            Transaction t;
            qc_get_processed(i, &t);
            printf("  #%d  %s | Acct: %s | %s | Amount: %.2f\n",
                   i + 1, t.customer_name, t.account_number,
                   qc_tx_type_str(t.transaction_type), t.amount);
        }
    }
    printf("============================================\n\n");
}

static void print_menu(void) {
    printf("\n");
    printf("========================================\n");
    printf(" Bank Transaction Processing (Queue)\n");
    printf("========================================\n");
    if (!qc_is_empty()) {
        printf("  *** Pending transaction: only 2 or 6 until processed ***\n");
        printf("  2. Process Transaction (Dequeue)\n");
        printf("  6. Exit\n");
    } else {
        printf("  1. Add Transaction (Enqueue)\n");
        printf("  2. Process Transaction (not available — queue empty)\n");
        printf("  3. Display Pending Transactions\n");
        printf("  4. Display Processed Transactions\n");
        printf("  5. Queue Status\n");
        printf("  6. Exit\n");
    }
    printf("----------------------------------------\n");
    printf("Choice: ");
}

static void queue_status(void) {
    printf("\n--- Queue status ---\n");
    printf("  Pending count : %d\n", qc_pending_count());
    printf("  Capacity      : %d\n", QC_MAX_QUEUE);
    printf("  Queue empty   : %s\n", qc_is_empty() ? "yes" : "no");
    printf("  Queue full    : %s\n", qc_is_full() ? "yes" : "no");
    printf("--------------------\n\n");
}

int main(void) {
    int choice;

    printf("\n*** Bank Transaction Processing System Using Queue ***\n");
    printf("FIFO (First Come First Serve) — array-based circular queue.\n");

    for (;;) {
        print_menu();
        if (scanf("%d", &choice) != 1) {
            flush_line();
            printf("Invalid input.\n");
            continue;
        }
        flush_line();

        if (!qc_is_empty()) {
            switch (choice) {
                case 2:
                    dequeue();
                    break;
                case 6:
                    printf("\nExiting. Goodbye.\n\n");
                    return 0;
                default:
                    printf("\nOnly option 2 (Process) or 6 (Exit) is available now.\n");
                    break;
            }
            continue;
        }

        switch (choice) {
            case 1:
                add_transaction_interactive();
                break;
            case 2:
                printf("\nQueue is empty. Nothing to process.\n\n");
                break;
            case 3:
                display_queue();
                break;
            case 4:
                display_processed();
                break;
            case 5:
                queue_status();
                break;
            case 6:
                printf("\nExiting. Goodbye.\n\n");
                return 0;
            default:
                printf("Invalid choice. Try 1-6.\n");
                break;
        }
    }
}
