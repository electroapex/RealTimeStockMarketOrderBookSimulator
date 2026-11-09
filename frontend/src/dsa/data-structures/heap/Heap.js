/**
 * Min-heap implementation for priority-based data processing.
 *
 * Maintains elements according to their priority and provides
 * efficient access to the lowest-priority element (min-heap).
 * Can be inverted to a max-heap by providing a custom comparator.
 *
 * Time complexity:
 *   insert  O(log n)
 *   remove  O(log n)
 *   peek    O(1)
 *   size    O(1)
 *
 * Used in the application for:
 *   - Ranking the top five gainers, losers and most-active instruments
 *     without sorting the whole market (features/markets/marketSlice.js)
 */
export class Heap {
    data = [];
    compare;
    /**
     * Create a new Heap.
     * @param comparator - Comparison function. Return negative if a < b,
     *   positive if a > b, 0 if equal. Default is ascending (min-heap).
     */
    constructor(comparator) {
        this.compare = comparator ?? ((a, b) => a - b);
    }
    /** Number of elements in the heap. */
    get size() {
        return this.data.length;
    }
    /** Return the root element without removing it. Throws if empty. */
    peek() {
        if (this.data.length === 0) {
            throw new Error('Heap is empty');
        }
        return this.data[0];
    }
    /** Insert an element into the heap. O(log n) */
    insert(value) {
        this.data.push(value);
        this.bubbleUp(this.data.length - 1);
    }
    /** Remove and return the root element. Throws if empty. O(log n) */
    remove() {
        if (this.data.length === 0) {
            throw new Error('Heap is empty');
        }
        const root = this.data[0];
        const last = this.data.pop();
        if (this.data.length > 0) {
            this.data[0] = last;
            this.sinkDown(0);
        }
        return root;
    }
    /** Return all elements sorted (does not mutate the heap). */
    sorted() {
        const copy = [...this.data];
        const result = [];
        const heap = new Heap(this.compare);
        for (const item of copy) {
            heap.insert(item);
        }
        while (heap.size > 0) {
            result.push(heap.remove());
        }
        return result;
    }
    /** Remove all elements. */
    clear() {
        this.data = [];
    }
    /** Convert to array (unordered). */
    toArray() {
        return [...this.data];
    }
    bubbleUp(index) {
        while (index > 0) {
            const parent = Math.floor((index - 1) / 2);
            if (this.compare(this.data[index], this.data[parent]) >= 0)
                break;
            [this.data[index], this.data[parent]] = [this.data[parent], this.data[index]];
            index = parent;
        }
    }
    sinkDown(index) {
        const length = this.data.length;
        while (true) {
            let smallest = index;
            const left = 2 * index + 1;
            const right = 2 * index + 2;
            if (left < length && this.compare(this.data[left], this.data[smallest]) < 0) {
                smallest = left;
            }
            if (right < length && this.compare(this.data[right], this.data[smallest]) < 0) {
                smallest = right;
            }
            if (smallest === index)
                break;
            [this.data[index], this.data[smallest]] = [this.data[smallest], this.data[index]];
            index = smallest;
        }
    }
}
