/**
 * Hash Table implementation using separate chaining for collision resolution.
 *
 * Provides O(1) average-case lookup, insertion, and deletion.
 * Uses a fixed number of buckets with linked-list chaining.
 *
 * Time complexity (average):   Time complexity (worst):
 *   get      O(1)                O(n)
 *   set      O(1)                O(n)
 *   delete   O(1)                O(n)
 *   has      O(1)                O(n)
 *
 * Used in the application for:
 *   - O(1) average price-alert lookup by symbol on every quote tick
 *     (features/alerts/alertsSlice.js, consumed by services/websocket/socket.js)
 */
export class HashTable {
    buckets;
    size = 0;
    hashFn;
    capacity;
    /**
     * @param hashFn - Function that maps a key to a non-negative integer.
     * @param capacity - Number of buckets (default 64).
     */
    constructor(hashFn, capacity = 64) {
        this.hashFn = hashFn;
        this.capacity = capacity;
        this.buckets = Array.from({ length: capacity }, () => []);
    }
    /** Number of key-value pairs stored. */
    get length() {
        return this.size;
    }
    /** Retrieve a value by key. Returns undefined if not found. O(1) average */
    get(key) {
        const bucket = this.getBucket(key);
        const pair = bucket.find(([k]) => k === key);
        return pair?.[1];
    }
    /** Set (insert or update) a key-value pair. O(1) average */
    set(key, value) {
        const bucket = this.getBucket(key);
        const existing = bucket.find(([k]) => k === key);
        if (existing) {
            existing[1] = value;
        }
        else {
            bucket.push([key, value]);
            this.size++;
        }
    }
    /** Check if a key exists. O(1) average */
    has(key) {
        const bucket = this.getBucket(key);
        return bucket.some(([k]) => k === key);
    }
    /** Delete a key-value pair. Returns true if deleted. O(1) average */
    delete(key) {
        const bucket = this.getBucket(key);
        const index = bucket.findIndex(([k]) => k === key);
        if (index === -1)
            return false;
        bucket.splice(index, 1);
        this.size--;
        return true;
    }
    /** Return all keys. */
    keys() {
        return this.buckets.flat().map(([k]) => k);
    }
    /** Return all values. */
    values() {
        return this.buckets.flat().map(([, v]) => v);
    }
    /** Return all key-value pairs. */
    entries() {
        return this.buckets.flat();
    }
    /** Remove all entries. */
    clear() {
        this.buckets = Array.from({ length: this.capacity }, () => []);
        this.size = 0;
    }
    getBucket(key) {
        const index = Math.abs(this.hashFn(key)) % this.capacity;
        return this.buckets[index];
    }
}
