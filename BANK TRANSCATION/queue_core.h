#ifndef QUEUE_CORE_H
#define QUEUE_CORE_H

#include <stddef.h>

#define QC_MAX_QUEUE 50
#define QC_NAME_LEN  100
#define QC_ACCT_LEN  32

typedef enum {
    TX_DEPOSIT = 1,
    TX_WITHDRAWAL = 2,
    TX_BALANCE = 3
} TxType;

typedef struct {
    char customer_name[QC_NAME_LEN];
    char account_number[QC_ACCT_LEN];
    TxType transaction_type;
    double amount;
} Transaction;

const char *qc_tx_type_str(TxType t);

int qc_is_empty(void);
int qc_is_full(void);
int qc_pending_count(void);
int qc_processed_count(void);

/* 0 = ok, -1 = pending exists (process first), -2 = full */
int qc_try_enqueue(const Transaction *t);

/* 0 = ok (*out filled), -1 = empty */
int qc_try_dequeue(Transaction *out);

/* FIFO index i in [0, count) */
int qc_get_pending(int i, Transaction *out);

int qc_get_processed(int i, Transaction *out);

#endif
