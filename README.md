# Bank Transaction Processing System Using Queues

## Overview

The **Bank Transaction Processing System Using Queues** is a Data Structures project implemented in **C** with a simple **HTML and CSS interface**. The system simulates real-world banking operations by managing customer transactions using the **Queue** data structure, which follows the **First-In-First-Out (FIFO)** principle.

## Features

* Add customer transactions to the queue
* Process transactions in FIFO order
* Support for:

  * Deposit
  * Withdrawal
  * Balance Inquiry
* Display pending transactions
* Simple and user-friendly interface
* Efficient queue implementation using C

## Technologies Used

* **C Programming**
* **Queue Data Structure**
* **HTML**
* **CSS**
* **Winsock API (Windows Socket Programming)**

## Project Structure

```
BANK TRANSACTION
│
├── bank_queue.c        # Main queue operations
├── bank_server.c       # HTTP server implementation
├── queue_core.c        # Queue logic implementation
├── queue_core.h        # Header file
├── index.html          # Frontend interface
├── styles.css          # Styling for the interface
├── bank_queue.exe
└── bank_server.exe
```

## Queue Operations

* **Enqueue** – Add a transaction to the queue.
* **Dequeue** – Process and remove the first transaction from the queue.
* **Display** – Show all pending transactions.
* **Exit** – Terminate the system.

## Compilation

Compile the server:

```bash
gcc -std=c11 -Wall -Wextra -o bank_server.exe bank_server.c queue_core.c -lws2_32
```

Compile the queue program:

```bash
gcc -std=c11 -Wall -Wextra -o bank_queue.exe bank_queue.c queue_core.c
```

## Running the Project

Start the HTTP server:

```bash
.\bank_server.exe
```

Open the application in your browser:

```
http://127.0.0.1:8080/
```

To run the queue program in the terminal:

```bash
.\bank_queue.exe
```

## Working Principle

The system uses the **Queue** data structure to manage transactions. Customer requests are inserted into the queue using the **enqueue** operation and processed sequentially using the **dequeue** operation, ensuring fairness and organized transaction handling.

## Applications

* Banking systems
* Customer service management
* Ticket reservation systems
* Task scheduling systems

## Author
DHARSHINI MADHESWARAN,
DIYASRE K and
HARIPRASATH D.

Developed as a **Data Structures Project** to demonstrate the practical implementation of Queue data structures in banking transaction management.
