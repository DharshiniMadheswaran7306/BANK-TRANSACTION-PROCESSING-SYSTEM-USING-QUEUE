#include "queue_core.h"
#include <string.h>

static Transaction queue[QC_MAX_QUEUE];
static int front = 0;
static int rear = 0;
static int count = 0;

static Transaction processed[QC_MAX_QUEUE];
static int processed_count = 0;

const char *qc_tx_type_str(TxType t) {
    switch (t) {
        case TX_DEPOSIT:    return "Deposit";
        case TX_WITHDRAWAL: return "Withdrawal";
        case TX_BALANCE:    return "Balance Inquiry";
        default:            return "Unknown";
    }
}

int qc_is_empty(void) {
    return count == 0;
}

int qc_is_full(void) {
    return count == QC_MAX_QUEUE;
}

int qc_pending_count(void) {
    return count;
}

int qc_processed_count(void) {
    return processed_count;
}

int qc_try_enqueue(const Transaction *t) {
    if (count > 0) {
        return -1;
    }
    if (count == QC_MAX_QUEUE) {
        return -2;
    }
    queue[rear] = *t;
    rear = (rear + 1) % QC_MAX_QUEUE;
    count++;
    return 0;
}

int qc_try_dequeue(Transaction *out) {
    if (count == 0) {
        return -1;
    }
    Transaction t = queue[front];
    front = (front + 1) % QC_MAX_QUEUE;
    count--;
    if (processed_count < QC_MAX_QUEUE) {
        processed[processed_count++] = t;
    }
    if (out) {
        *out = t;
    }
    return 0;
}

int qc_get_pending(int i, Transaction *out) {
    if (!out || i < 0 || i >= count) {
        return -1;
    }
    int idx = front;
    for (int k = 0; k < i; k++) {
        idx = (idx + 1) % QC_MAX_QUEUE;
    }
    *out = queue[idx];
    return 0;
}

int qc_get_processed(int i, Transaction *out) {
    if (!out || i < 0 || i >= processed_count) {
        return -1;
    }
    *out = processed[i];
    return 0;
}
