#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_BOOKS 500
#define TITLE_LEN 120
#define AUTHOR_LEN 80
#define TAG_LEN 40
#define LANG_LEN 30

typedef struct {
    int id;
    char title[TITLE_LEN];
    char author[AUTHOR_LEN];   /* May be empty "" if not recorded */
    char tag[TAG_LEN];
    char language[LANG_LEN];
    int available;             /* 1 = available, 0 = issued */
} Book;

/* Convert src into a lowercase copy in dst (always null-terminated) */
void to_lower_copy(char *dst, const char *src, size_t dst_size) {
    if (!dst || dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    while (i + 1 < dst_size && src[i] != '\0') {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

/* Internal function: insert a book into the catalog array (not exposed to users) */
int insert_book(Book catalog[], int *count, int id,
                const char *title, const char *author,
                const char *tag, const char *language, int available) {
    if (!catalog || !count || *count >= MAX_BOOKS) {
        return 0; /* Catalog full or invalid pointer */
    }
    if (!title || title[0] == '\0') {
        return 0; /* Title is required */
    }

    Book *b = &catalog[*count];
    b->id = id;

    snprintf(b->title, TITLE_LEN, "%s", title);
    snprintf(b->author, AUTHOR_LEN, "%s", author ? author : "");
    snprintf(b->tag, TAG_LEN, "%s", tag && tag[0] ? tag : "General");
    snprintf(b->language, LANG_LEN, "%s", language && language[0] ? language : "English");
    b->available = (available != 0) ? 1 : 0;

    (*count)++;
    return 1;
}
/* Trim trailing '\r' and '\n' from a line */
void strip_newline(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

/* Load books from books.txt using '|' delimiter:
   Format: id|title|author|tag|language|available */
int load_books_from_file(const char *filename, Book catalog[], int *count) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        fprintf(stderr, "Error: Could not open %s\n", filename);
        return 0;
    }

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue; /* Skip blank lines */

        /* Note: strtok modifies line and skips adjacent delimiters */
        char *id_str    = strtok(line, "|");
        char *title_str = strtok(NULL, "|");
        char *auth_str  = strtok(NULL, "|");
        char *tag_str   = strtok(NULL, "|");
        char *lang_str  = strtok(NULL, "|");
        char *avail_str = strtok(NULL, "|");

        if (!id_str || !title_str || !auth_str || !tag_str || !lang_str || !avail_str) {
            fprintf(stderr, "Skipping malformed line in %s\n", filename);
            continue;
        }

        int id = atoi(id_str);
        int available = atoi(avail_str);

        insert_book(catalog, count, id, title_str, auth_str, tag_str, lang_str, available);
    }

    fclose(fp);
    return 1;
}

/* Optional fallback: read a single query line from query.txt when no CLI args are passed.
   Format in query.txt: title_prefix|author_prefix|tag|language */
int read_query_from_file(const char *filename,
                         char *title_q, size_t title_sz,
                         char *author_q, size_t author_sz,
                         char *tag_q, size_t tag_sz,
                         char *lang_q, size_t lang_sz) {
    FILE *fp = fopen(filename, "r");
    if (!fp) return 0;

    char line[512];
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return 0;
    }
    fclose(fp);
    strip_newline(line);

    char *t = strtok(line, "|");
    char *a = strtok(NULL, "|");
    char *g = strtok(NULL, "|");
    char *l = strtok(NULL, "|");

    snprintf(title_q, title_sz, "%s", t ? t : "");
    snprintf(author_q, author_sz, "%s", a ? a : "");
    snprintf(tag_q, tag_sz, "%s", g ? g : "");
    snprintf(lang_q, lang_sz, "%s", l ? l : "");
    return 1;
}
/* Compare two characters case-insensitively */
static int cmp_char_ci(char a, char b) {
    unsigned char ua = (unsigned char)tolower((unsigned char)a);
    unsigned char ub = (unsigned char)tolower((unsigned char)b);
    if (ua < ub) return -1;
    if (ua > ub) return 1;
    return 0;
}

/* Case-insensitive full string comparison (for qsort by title) */
int cmp_str_ci(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        int d = cmp_char_ci(a[i], b[i]);
        if (d != 0) return d;
        i++;
    }
    if (a[i] == '\0' && b[i] == '\0') return 0;
    return (a[i] == '\0') ? -1 : 1;
}

/* Case-insensitive prefix comparison up to n characters:
   returns <0 if title prefix < query, 0 if title starts with query, >0 if title prefix > query */
int cmp_prefix_ci(const char *title, const char *lower_query, size_t q_len) {
    for (size_t i = 0; i < q_len; i++) {
        if (title[i] == '\0') {
            return -1; /* Title is shorter than query prefix */
        }
        char t_low = (char)tolower((unsigned char)title[i]);
        char q_low = lower_query[i]; /* Already lowercased once before loop */
        if (t_low < q_low) return -1;
        if (t_low > q_low) return 1;
    }
    return 0; /* First q_len chars match: title starts with lower_query */
}

/* qsort comparator: sort Book structs by title (case-insensitive) */
int compare_books_by_title(const void *pa, const void *pb) {
    const Book *a = (const Book *)pa;
    const Book *b = (const Book *)pb;
    int r = cmp_str_ci(a->title, b->title);
    if (r != 0) return r;
    return (a->id > b->id) - (a->id < b->id); /* Tie-breaker by id */
}

void sort_books_by_title(Book catalog[], int count) {
    if (!catalog || count <= 1) return;
    qsort(catalog, (size_t)count, sizeof(Book), compare_books_by_title);
}

/* Lower-bound binary search: finds the FIRST index i in [0, count)
   where catalog[i].title >= lower_query (comparing first q_len chars).
   Also records comparison count for DSA visibility. */
int binary_search_prefix_start(const Book catalog[], int count,
                               const char *lower_query, size_t q_len,
                               int *comparisons) {
    int lo = 0;
    int hi = count; /* Search space [lo, hi) */
    int comps = 0;

    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        comps++;
        int c = cmp_prefix_ci(catalog[mid].title, lower_query, q_len);
        if (c < 0) {
            lo = mid + 1; /* mid's prefix comes before query */
        } else {
            hi = mid;     /* mid's prefix is >= query; look left for first match */
        }
    }

    if (comparisons) *comparisons = comps;
    return lo; /* May equal `count` if no book is >= query */
}
/* Case-insensitive substring check: returns 1 if needle appears inside haystack */
int contains_ci(const char *haystack, const char *needle) {
    if (!needle || needle[0] == '\0') return 1;
    if (!haystack) return 0;

    size_t h_len = strlen(haystack);
    size_t n_len = strlen(needle);
    if (n_len > h_len) return 0;

    for (size_t i = 0; i <= h_len - n_len; i++) {
        size_t j = 0;
        while (j < n_len && cmp_char_ci(haystack[i + j], needle[j]) == 0) {
            j++;
        }
        if (j == n_len) return 1;
    }
    return 0;
}

/* Escape '\' and '"' when printing JSON strings */
void print_json_escaped(const char *s) {
    if (!s) return;
    for (size_t i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '\\' || c == '"') {
            putchar('\\');
            putchar(c);
        } else if (c == '\n') {
            printf("\\n");
        } else if (c == '\r') {
            printf("\\r");
        } else {
            putchar(c);
        }
    }
}

/* Search catalog using binary search (when title prefix is provided)
   and apply optional author, tag, and language filters, printing JSON. */
void search_and_print_json(const Book catalog[], int count,
                           const char *title_q, const char *author_q,
                           const char *tag_q, const char *lang_q) {
    char lower_title[TITLE_LEN];
    to_lower_copy(lower_title, title_q ? title_q : "", sizeof(lower_title));
    size_t t_len = strlen(lower_title);

    int start_idx = 0;
    int end_idx = count;
    int comparisons = 0;
    const char *method = "Linear Filter Scan";

    if (t_len > 0) {
        method = "Binary Search (Prefix) + Filter";
        start_idx = binary_search_prefix_start(catalog, count, lower_title, t_len, &comparisons);
        end_idx = start_idx;
        while (end_idx < count && cmp_prefix_ci(catalog[end_idx].title, lower_title, t_len) == 0) {
            end_idx++;
        }
    }

    int match_indices[MAX_BOOKS];
    int match_count = 0;

    int filter_tag = (tag_q && tag_q[0] != '\0' && cmp_str_ci(tag_q, "all") != 0);
    int filter_lang = (lang_q && lang_q[0] != '\0' && cmp_str_ci(lang_q, "all") != 0);

    for (int i = start_idx; i < end_idx; i++) {
        const Book *b = &catalog[i];

        if (!contains_ci(b->author, author_q)) continue;
        if (filter_tag && cmp_str_ci(b->tag, tag_q) != 0) continue;
        if (filter_lang && cmp_str_ci(b->language, lang_q) != 0) continue;

        match_indices[match_count++] = i;
    }

    printf("{\n");
    printf("  \"algorithm\": \"");
    print_json_escaped(method);
    printf("\",\n");
    printf("  \"comparisons\": %d,\n", comparisons);
    printf("  \"totalCatalog\": %d,\n", count);
    printf("  \"count\": %d,\n", match_count);
    printf("  \"results\": [\n");

    for (int m = 0; m < match_count; m++) {
        const Book *b = &catalog[match_indices[m]];
        printf("    {\n");
        printf("      \"id\": %d,\n", b->id);
        printf("      \"title\": \"");
        print_json_escaped(b->title);
        printf("\",\n");
        printf("      \"author\": \"");
        print_json_escaped(b->author);
        printf("\",\n");
        printf("      \"tag\": \"");
        print_json_escaped(b->tag);
        printf("\",\n");
        printf("      \"language\": \"");
        print_json_escaped(b->language);
        printf("\",\n");
        printf("      \"available\": %s\n", b->available ? "true" : "false");
        printf("    }%s\n", (m + 1 < match_count) ? "," : "");
    }

    printf("  ]\n");
    printf("}\n");
}
int main(int argc, char *argv[]) {
    Book catalog[MAX_BOOKS];
    int book_count = 0;

    /* Adjust path if running from a different working directory, e.g., "c_logic/books.txt" */
    const char *books_file = "books.txt";
    const char *query_file = "query.txt";

    if (!load_books_from_file(books_file, catalog, &book_count)) {
        fprintf(stderr, "Failed to load catalog from %s\n", books_file);
        return 1;
    }

    char title_q[TITLE_LEN] = "";
    char author_q[AUTHOR_LEN] = "";
    char tag_q[TAG_LEN] = "";
    char lang_q[LANG_LEN] = "";

    if (argc > 1) {
        /* CLI format: ./library_dsa "<title_prefix>" "<author_part>" "<tag>" "<language>" */
        snprintf(title_q, sizeof(title_q), "%s", argv[1]);
        snprintf(author_q, sizeof(author_q), "%s", (argc > 2) ? argv[2] : "");
        snprintf(tag_q, sizeof(tag_q), "%s", (argc > 3) ? argv[3] : "");
        snprintf(lang_q, sizeof(lang_q), "%s", (argc > 4) ? argv[4] : "");
    } else {
        /* Fallback when no CLI arguments are provided */
        if (!read_query_from_file(query_file,
                                  title_q, sizeof(title_q),
                                  author_q, sizeof(author_q),
                                  tag_q, sizeof(tag_q),
                                  lang_q, sizeof(lang_q))) {
            /* Default to empty query so filter-only or full-catalog checks still run */
            title_q[0] = '\0';
            author_q[0] = '\0';
            tag_q[0] = '\0';
            lang_q[0] = '\0';
        }
    }

    /* Sort once before searching so binary search works accurately */
    sort_books_by_title(catalog, book_count);

    search_and_print_json(catalog, book_count, title_q, author_q, tag_q, lang_q);

    return 0;
}