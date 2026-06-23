
 

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "queue_core.h"

#define HTTP_PORT 8080
#define RECV_BUF  32768
#define OUT_BUF   98304

static char g_flash[512];

static void set_flash(const char *msg) {
    strncpy(g_flash, msg, sizeof(g_flash) - 1);
    g_flash[sizeof(g_flash) - 1] = '\0';
}

static int hex_val(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + c - 'a';
    if (c >= 'A' && c <= 'F') return 10 + c - 'A';
    return -1;
}

static void url_decode(char *s) {
    char *w = s;
    for (char *r = s; *r; r++) {
        if (*r == '+') {
            *w++ = ' ';
        } else if (*r == '%' && r[1] && r[2]) {
            int h1 = hex_val((unsigned char)r[1]);
            int h2 = hex_val((unsigned char)r[2]);
            if (h1 >= 0 && h2 >= 0) {
                *w++ = (char)(h1 * 16 + h2);
                r += 2;
            } else {
                *w++ = *r;
            }
        } else {
            *w++ = *r;
        }
    }
    *w = '\0';
}

static int form_get(const char *body, const char *key, char *out, size_t outsz) {
    char pat[128];
    snprintf(pat, sizeof(pat), "%s=", key);
    size_t plen = strlen(pat);
    const char *p = body;
    for (;;) {
        const char *q = strstr(p, pat);
        if (!q) {
            return -1;
        }
        if (q != body && q[-1] != '&') {
            p = q + 1;
            continue;
        }
        q += plen;
        const char *end = strchr(q, '&');
        size_t len = end ? (size_t)(end - q) : strlen(q);
        if (len >= outsz) {
            len = outsz - 1;
        }
        memcpy(out, q, len);
        out[len] = '\0';
        url_decode(out);
        return 0;
    }
}

static void html_escape(const char *in, char *out, size_t outsz) {
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 8 < outsz; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '&') {
            memcpy(out + j, "&amp;", 5);
            j += 5;
        } else if (c == '<') {
            memcpy(out + j, "&lt;", 4);
            j += 4;
        } else if (c == '>') {
            memcpy(out + j, "&gt;", 4);
            j += 4;
        } else if (c == '"') {
            memcpy(out + j, "&quot;", 6);
            j += 6;
        } else {
            out[j++] = (char)c;
        }
    }
    out[j] = '\0';
}

static int send_all(SOCKET s, const char *data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(s, data + sent, (int)(len - sent), 0);
        if (n <= 0) {
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

static int send_str(SOCKET s, const char *data) {
    return send_all(s, data, strlen(data));
}

static long header_content_length(const char *headers) {
    const char *p = headers;
    for (;;) {
        const char *line = p;
        const char *nl = strstr(p, "\r\n");
        if (!nl) {
            break;
        }
        if (line == nl) {
            break;
        }
        if (_strnicmp(line, "Content-Length:", 15) == 0) {
            return strtol(line + 15, NULL, 10);
        }
        p = nl + 2;
    }
    return -1;
}

static int read_http_request(SOCKET s, char *buf, size_t bufsz, char **out_body) {
    size_t total = 0;
    *out_body = NULL;
    for (;;) {
        if (total >= bufsz - 1) {
            return -1;
        }
        int n = recv(s, buf + total, (int)(bufsz - 1 - total), 0);
        if (n <= 0) {
            return -1;
        }
        total += (size_t)n;
        buf[total] = '\0';
        char *hdr_end = strstr(buf, "\r\n\r\n");
        if (!hdr_end) {
            continue;
        }
        long clen = header_content_length(buf);
        size_t head_len = (size_t)(hdr_end - buf + 4);
        *out_body = buf + head_len;
        if (clen < 0) {
            buf[total] = '\0';
            return (int)total;
        }
        size_t need = head_len + (size_t)clen;
        while (total < need && total < bufsz - 1) {
            n = recv(s, buf + total, (int)(bufsz - 1 - total), 0);
            if (n <= 0) {
                return -1;
            }
            total += (size_t)n;
        }
        if (need < bufsz) {
            buf[need] = '\0';
        } else {
            buf[bufsz - 1] = '\0';
        }
        *out_body = buf + head_len;
        return (int)total;
    }
}

static void build_main_page(char *out, size_t outsz) {
    char msg_html[640];
    char esc[256];
    char rowbuf[1024];

    msg_html[0] = '\0';
    if (g_flash[0]) {
        html_escape(g_flash, esc, sizeof(esc));
        snprintf(msg_html, sizeof(msg_html),
                 "<div class=\"messages info\" role=\"status\">%s</div>", esc);
        g_flash[0] = '\0';
    }

    int pending = qc_pending_count();
    int add_disabled = pending > 0 ? 1 : 0;
    int proc_disabled = pending == 0 ? 1 : 0;

    char pending_rows[8192];
    pending_rows[0] = '\0';
    if (pending == 0) {
        snprintf(pending_rows, sizeof(pending_rows),
                 "<tr><td colspan=\"5\" class=\"table-empty\">No pending "
                 "transactions.</td></tr>");
    } else {
        for (int i = 0; i < pending; i++) {
            Transaction t;
            qc_get_pending(i, &t);
            char en[QC_NAME_LEN * 6], ea[QC_ACCT_LEN * 6], et[64];
            html_escape(t.customer_name, en, sizeof(en));
            html_escape(t.account_number, ea, sizeof(ea));
            html_escape(qc_tx_type_str(t.transaction_type), et, sizeof(et));
            if (t.transaction_type == TX_BALANCE) {
                snprintf(rowbuf, sizeof(rowbuf),
                         "<tr><td>%d</td><td>%s</td><td>%s</td><td>%s</td><td>&mdash;</td></tr>",
                         i + 1, en, ea, et);
            } else {
                snprintf(rowbuf, sizeof(rowbuf),
                         "<tr><td>%d</td><td>%s</td><td>%s</td><td>%s</td><td>%.2f</td></tr>",
                         i + 1, en, ea, et, t.amount);
            }
            strncat(pending_rows, rowbuf, sizeof(pending_rows) - strlen(pending_rows) - 1);
        }
    }

    char proc_rows[8192];
    proc_rows[0] = '\0';
    int pn = qc_processed_count();
    if (pn == 0) {
        snprintf(proc_rows, sizeof(proc_rows),
                 "<tr><td colspan=\"5\" class=\"table-empty\">No processed transactions "
                 "yet.</td></tr>");
    } else {
        for (int i = 0; i < pn; i++) {
            Transaction t;
            qc_get_processed(i, &t);
            char en[QC_NAME_LEN * 6], ea[QC_ACCT_LEN * 6], et[64];
            html_escape(t.customer_name, en, sizeof(en));
            html_escape(t.account_number, ea, sizeof(ea));
            html_escape(qc_tx_type_str(t.transaction_type), et, sizeof(et));
            if (t.transaction_type == TX_BALANCE) {
                snprintf(rowbuf, sizeof(rowbuf),
                         "<tr><td>%d</td><td>%s</td><td>%s</td><td>%s</td><td>&mdash;</td></tr>",
                         i + 1, en, ea, et);
            } else {
                snprintf(rowbuf, sizeof(rowbuf),
                         "<tr><td>%d</td><td>%s</td><td>%s</td><td>%s</td><td>%.2f</td></tr>",
                         i + 1, en, ea, et, t.amount);
            }
            strncat(proc_rows, rowbuf, sizeof(proc_rows) - strlen(proc_rows) - 1);
        }
    }

    snprintf(out, outsz,
             "<!DOCTYPE html>\r\n"
             "<html lang=\"en\">\r\n<head>\r\n<meta charset=\"UTF-8\" />\r\n"
             "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\" />\r\n"
             "<title>Bank Transaction Processing System</title>\r\n"
             "<link rel=\"stylesheet\" href=\"/styles.css\" />\r\n</head>\r\n<body>\r\n"
             "<div class=\"page-wrap\">\r\n"
             "<header><h1>Bank Transaction Processing System Using Queue</h1>\r\n"
             "<p class=\"subtitle\">FIFO — C backend (queue_core.c) on port %d</p></header>\r\n"
             "<section class=\"card\"><h2>New transaction</h2>\r\n"
             "<form method=\"POST\" action=\"/add\" class=\"form-grid\">"
             "<div><label>Customer name</label>"
             "<input type=\"text\" name=\"customerName\" required /></div>"
             "<div><label>Account number</label>"
             "<input type=\"text\" name=\"accountNumber\" required /></div>"
             "<div><label>Transaction type</label>"
             "<select name=\"txType\">"
             "<option value=\"deposit\">Deposit</option>"
             "<option value=\"withdrawal\">Withdrawal</option>"
             "<option value=\"balance\">Balance inquiry</option>"
             "</select></div>"
             "<div><label>Amount</label>"
             "<input type=\"text\" name=\"amount\" placeholder=\"0.00\" /></div>"
             "<div class=\"btn-row\">"
             "<button type=\"submit\" class=\"btn-primary\" %s>Add transaction "
             "(enqueue)</button></div></form>\r\n"
             "<form method=\"POST\" action=\"/process\" style=\"display:inline\">"
             "<button type=\"submit\" class=\"btn-secondary\" %s>Process transaction "
             "(dequeue)</button></form>\r\n"
             "<form method=\"POST\" action=\"/display\" style=\"display:inline\">"
             "<button type=\"submit\" class=\"btn-outline\" %s>Display transactions"
             "</button></form>\r\n"
             "<form method=\"POST\" action=\"/exit\" style=\"display:inline\">"
             "<button type=\"submit\" class=\"btn-danger\">Exit server</button></form>\r\n"
             "%s"
             "<p class=\"static-note\">Queue logic runs in this C server. Console: "
             "<code>bank_queue.exe</code></p></section>\r\n"
             "<section class=\"card\"><h2>Queue status</h2><div class=\"status-bar\">"
             "<div class=\"status-item\"><strong>Pending</strong><span>%d</span></div>"
             "<div class=\"status-item\"><strong>Capacity</strong><span>%d</span></div>"
             "<div class=\"status-item\"><strong>Queue full</strong><span>%s</span></div>"
             "<div class=\"status-item\"><strong>Queue empty</strong><span>%s</span></div>"
             "</div></section>\r\n"
             "<div class=\"two-cols\">"
             "<section class=\"card\"><h2>Pending</h2><div class=\"table-wrap\"><table>"
             "<thead><tr><th>#</th><th>Customer</th><th>Account</th><th>Type</th>"
             "<th>Amount</th></tr></thead><tbody>%s</tbody></table></div></section>\r\n"
             "<section class=\"card\"><h2>Processed</h2><div class=\"table-wrap\"><table>"
             "<thead><tr><th>#</th><th>Customer</th><th>Account</th><th>Type</th>"
             "<th>Amount</th></tr></thead><tbody>%s</tbody></table></div></section>\r\n"
             "</div><footer>Stop with Exit server or Ctrl+C in the terminal.</footer>\r\n"
             "</div></body></html>\r\n",
             HTTP_PORT, add_disabled ? "disabled" : "", proc_disabled ? "disabled" : "",
             add_disabled ? "disabled" : "", msg_html, pending, QC_MAX_QUEUE,
             qc_is_full() ? "yes" : "no", qc_is_empty() ? "yes" : "no", pending_rows,
             proc_rows);
}

static int send_file_response(SOCKET s, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        send_str(s, "HTTP/1.1 404 Not Found\r\nConnection: close\r\n"
                    "Content-Length: 0\r\n\r\n");
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > 1000000) {
        fclose(f);
        send_str(s, "HTTP/1.1 500 Internal Server Error\r\nConnection: close\r\n\r\n");
        return 0;
    }
    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return -1;
    }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';

    char hdr[128];
    snprintf(hdr, sizeof(hdr),
             "HTTP/1.1 200 OK\r\nContent-Type: text/css; charset=utf-8\r\n"
             "Content-Length: %zu\r\nConnection: close\r\n\r\n",
             rd);
    send_str(s, hdr);
    send_all(s, buf, rd);
    free(buf);
    return 0;
}

static void handle_post_add(const char *body) {
    char name[QC_NAME_LEN], acct[QC_ACCT_LEN], typ[32], amtstr[64];
    if (form_get(body, "customerName", name, sizeof(name)) != 0 ||
        form_get(body, "accountNumber", acct, sizeof(acct)) != 0 ||
        form_get(body, "txType", typ, sizeof(typ)) != 0) {
        set_flash("Missing form fields.");
        return;
    }
    form_get(body, "amount", amtstr, sizeof(amtstr));

    Transaction t;
    memset(&t, 0, sizeof(t));
    strncpy(t.customer_name, name, sizeof(t.customer_name) - 1);
    strncpy(t.account_number, acct, sizeof(t.account_number) - 1);

    if (strcmp(typ, "withdrawal") == 0) {
        t.transaction_type = TX_WITHDRAWAL;
    } else if (strcmp(typ, "balance") == 0) {
        t.transaction_type = TX_BALANCE;
        t.amount = 0;
    } else {
        t.transaction_type = TX_DEPOSIT;
    }

    if (t.transaction_type != TX_BALANCE) {
        char *end = NULL;
        t.amount = strtod(amtstr, &end);
        if (!amtstr[0] || t.amount < 0) {
            set_flash("Enter a valid non-negative amount.");
            return;
        }
    }

    int r = qc_try_enqueue(&t);
    if (r == -1) {
        set_flash("A transaction is pending — use Process first.");
        return;
    }
    if (r == -2) {
        set_flash("Queue is full.");
        return;
    }
    set_flash("transaction added to queue");
}

static void handle_post_process(void) {
    Transaction t;
    if (qc_try_dequeue(&t) != 0) {
        set_flash("Queue is empty — nothing to process.");
        return;
    }
    char buf[512];
    snprintf(buf, sizeof(buf), "processed transaction for %s", t.customer_name);
    set_flash(buf);
}

static int handle_client(SOCKET s) {
    static char buf[RECV_BUF];
    char *body = NULL;
    if (read_http_request(s, buf, sizeof(buf), &body) < 0) {
        return -1;
    }

    char method[8] = "";
    char path[256] = "";
    sscanf(buf, "%7s %255s", method, path);

    if (_stricmp(method, "POST") == 0 && body) {
        if (strcmp(path, "/exit") == 0) {
            const char *bye = "Server stopped. Goodbye.\r\n";
            char hdr[128];
            snprintf(hdr, sizeof(hdr),
                     "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\n"
                     "Connection: close\r\nContent-Length: %zu\r\n\r\n",
                     strlen(bye));
            send_str(s, hdr);
            send_str(s, bye);
            return 1;
        }
        if (strcmp(path, "/add") == 0) {
            handle_post_add(body);
        } else if (strcmp(path, "/process") == 0) {
            handle_post_process();
        } else if (strcmp(path, "/display") == 0) {
            set_flash("Displayed pending and processed lists.");
        }
        send_str(s, "HTTP/1.1 303 See Other\r\nLocation: /\r\nConnection: close\r\n"
                    "Content-Length: 0\r\n\r\n");
        return 0;
    }

    if (_stricmp(method, "GET") != 0) {
        send_str(s, "HTTP/1.1 405 Method Not Allowed\r\nConnection: close\r\n\r\n");
        return 0;
    }

    if (strcmp(path, "/") == 0) {
        static char page[OUT_BUF];
        build_main_page(page, sizeof(page));
        char hdr[128];
        size_t plen = strlen(page);
        snprintf(hdr, sizeof(hdr),
                 "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                 "Content-Length: %zu\r\nConnection: close\r\n\r\n",
                 plen);
        send_str(s, hdr);
        send_all(s, page, plen);
        return 0;
    }

    if (strcmp(path, "/styles.css") == 0) {
        send_file_response(s, "styles.css");
        return 0;
    }

    send_str(s, "HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
    return 0;
}

int main(void) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }

    SOCKET listen_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_fd == INVALID_SOCKET) {
        fprintf(stderr, "socket failed.\n");
        WSACleanup();
        return 1;
    }

    BOOL opt = TRUE;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(HTTP_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "bind failed (port %d in use?).\n", HTTP_PORT);
        closesocket(listen_fd);
        WSACleanup();
        return 1;
    }

    if (listen(listen_fd, SOMAXCONN) == SOCKET_ERROR) {
        fprintf(stderr, "listen failed.\n");
        closesocket(listen_fd);
        WSACleanup();
        return 1;
    }

    printf("\n*** Bank HTTP server (C backend + queue_core) ***\n");
    printf("Open in Chrome: http://127.0.0.1:%d/\n", HTTP_PORT);
    printf("Run this program from the project folder (needs styles.css).\n");
    printf("Press Ctrl+C to stop.\n\n");

    for (;;) {
        SOCKET client = accept(listen_fd, NULL, NULL);
        if (client == INVALID_SOCKET) {
            continue;
        }
        int st = handle_client(client);
        closesocket(client);
        if (st == 1) {
            break;
        }
    }

    closesocket(listen_fd);
    WSACleanup();
    return 0;
}

#else

#include <stdio.h>
int main(void) {
    fprintf(stderr, "bank_server.c is built for Windows (Winsock). Use bank_queue.c on other OS.\n");
    return 1;
}

#endif
