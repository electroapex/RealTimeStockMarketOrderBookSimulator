/**
 * FIFO Queue for ordered event processing.
 *
 * Maintains elements in insertion order and provides efficient
 * enqueue and dequeue operations.
 *
 * Time complexity:
 *   enqueue  O(1) amortized
 *   dequeue  O(1)
 *   peek     O(1)
 *   size     O(1)
 *
 * Used in the application for:
 *   - Buffering WebSocket messages in arrival order while a REST re-sync is
 *     in flight, then draining them after the snapshot
 *     (api/websocket/socket.js)
 */
export class Queue {
    items = [];
    head = 0;

    /** Number of elements in the queue. */
    get size() {
        return this.items.length - this.head;
    }

    /** Add an element to the back of the queue. O(1) amortized */
    enqueue(value) {
        this.items.push(value);
    }

    /** Remove and return the front element. Throws if empty. O(1) */
    dequeue() {
        if (this.size === 0) {
            throw new Error('Queue is empty');
        }
        const value = this.items[this.head];
        this.head++;
        if (this.head > this.items.length / 2) {
            this.items = this.items.slice(this.head);
            this.head = 0;
        }
        return value;
    }

    /** Return the front element without removing it. Throws if empty. O(1) */
    peek() {
        if (this.size === 0) {
            throw new Error('Queue is empty');
        }
        return this.items[this.head];
    }

    /** Check if the queue is empty. */
    isEmpty() {
        return this.size === 0;
    }

    /** Remove all elements. */
    clear() {
        this.items = [];
        this.head = 0;
    }

    /** Convert to array (front to back). */
    toArray() {
        return this.items.slice(this.head);
    }
}
