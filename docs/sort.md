# Sorting integer slices

Import [the sorting module](../lib/sort.plek) and pass a mutable view of the values you want to reorder. `sort` orders signed `i32` values from smallest to largest. `sort_by` accepts a [typed comparison function](functions.md). Both use bounded quicksort and may reorder equal keys.

```c
#import from "../lib/sort.plek" *
#import from [standard] *

fn descending(a: i32, b: i32) -> bool { return a > b }

fn main() {
    let values: i32[5] = 0
    values[1] = -1
    values[2] = 10
    sort_by(mut values[1..4], &descending)
    print(values[1])
}
```

Save the snippet under `examples/` or run `./plekc run examples/sort.plek` for a [complete example](../examples/sort.plek) that also checks the result of a merge sort. The module does not allocate on the heap or call external libraries.

## Choosing an algorithm

`n` is the number of items in the supplied view. `r` is the inclusive key range, `max - min + 1`. Scratch space is measured in `i32` elements. Time bounds assume constant-time comparisons and key extraction.

| Entry point | Stable | Worst-case time | Caller scratch | Additional stack |
| --- | --- | --- | --- | --- |
| `insertion_sort` | Yes | O(n²) | None | O(1) |
| `selection_sort` | No | O(n²) | None | O(1) |
| `bubble_sort` | Yes | O(n²) | None | O(1) |
| `quick_sort` | No | O(n log n) | None | O(log n) |
| `heap_sort` | No | O(n log n) | None | O(1) |
| `merge_sort` | Yes | O(n log n) | n | O(1) |
| `counting_sort` | Yes | O(n + r) | n + r | O(1) |
| `radix_sort` | Yes | O(4 × (n + 256)) | n | 256 counters plus O(1) |

The first six algorithms also have a `_by` form. Its last argument is `less: fn(i32, i32) -> bool`. Return true exactly when the first value should precede the second. Use a strict weak ordering. A stable sort preserves the input order when neither item precedes the other. Compare with `<` or `>` directly. Subtracting two signed values can overflow. The compiler checks the signature and the target's contracts. The caller must ensure consistent comparisons.

`counting_sort_by_key` and `radix_sort_by_key` take `key: fn(i32) -> i32` after scratch. These sort original values by a signed key, so items can be row numbers for another table. Keyed radix sort needs `2 * n` cells. Each successful keyed sort of at least two items evaluates its key once per item in input order. Counting sort also does this on shortage to determine the exact requirement. Radix sort checks capacity first.

## Handling insufficient storage

Merge, counting and radix sorts return `i32 or SortError`. Success contains the number of sorted items. Empty and one-element inputs always succeed without scratch. Supply a separate mutable buffer, even if both views are slices. The compiler rejects conflicting borrows.

```c
switch merge_sort(mut values, mut work) {
    case Ok(n) { print(n) }
    case Err(e) {
        print(e.required)
        print(e.available)
    }
}
```

On failure the input is unchanged. Scratch contents are unspecified inside the supplied slice. `required` uses `i64` because even two items can span 4,294,967,296 distinct integer keys. For a wide range, switch to radix or merge sort. Code can instead choose `sort` when reordering equal keys is acceptable.

## Implementation and tests

- Quicksort groups items below, equal to and above a middle pivot using [three-way partitioning](https://algs4.cs.princeton.edu/code/javadoc/edu/princeton/cs/algs4/Quick3way.html). Following [Musser's introspective sorting algorithm](https://webpages.charlotte.edu/rbunescu/courses/ou/cs4040/introsort.pdf#page=1), a path can make at most `2 * floor(log2(n))` partitions. A remaining large partition switches to heapsort. Insertion sort handles up to 16 elements.
- Merge sort alternates between the input and scratch, doubling the run width on each pass. The left run wins ties.
- Counting sort uses prefix counts to assign destinations in input order. Radix sort [processes the least significant digit first](https://opendatastructures.org/ods-cpp/11_2_Counting_Sort_Radix_So.html). Biasing a signed value by 2³¹ in `i64` preserves signed order in four unsigned bytes. Both implementations apply the resulting permutation in place. Each swap puts at least one item in its final slot for that pass.
- `make test-sort` runs [the independent rank tests](../tests/sort_tests.plek) twice, with default diagnostics and D2. Both run under a 1 MiB stack limit. CI also checks [the public API](../api/sort.api).

## Sorting a stream

[The command-line tool](../tools/number-sort.plek) reads one signed decimal per line. It grows its buffer as needed and prints the sorted values only after the entire input succeeds.

```sh
./plekc build tools/number-sort.plek -o number-sort
printf '%s\n' 42 -7 5 -7 | ./number-sort --reverse
```

The result is `42`, `5`, `-7` and `-7` on separate lines. Omit `--reverse` for ascending order. The tool uses [checked input](input.md) with a 4,096-scalar line buffer. A malformed number returns status 1, leaves stdout empty and prints a JSON error such as `{"error":"Digit","line":3,"offset":2}` to stderr. Lines start at one and offsets at zero. A capacity failure also returns 1. An unknown option returns 2.
