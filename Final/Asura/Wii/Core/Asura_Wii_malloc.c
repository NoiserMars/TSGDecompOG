/*
  The Wii build's general allocator: Doug Lea's malloc (version 2.7 series), configured for the console.
  Memory comes from Asura_Wii_GetHeapMem in place of sbrk, a failed request reports through Asura_Wii_OutOfMem,
  there is no mmap and the heap is never trimmed. Only the entry points the game uses are kept here.
*/

typedef unsigned long size_t;

void *Asura_Wii_GetHeapMem(int iSize);
void Asura_Wii_OutOfMem(void);

#define Void_t void

/* Configuration */

#define INTERNAL_SIZE_T size_t
#define CHUNK_SIZE_T unsigned int
#define PTR_UINT unsigned long

#define HAVE_MMAP 0
#define MORECORE Asura_Wii_GetHeapMem
#define MORECORE_FAILURE (-1)
#define MORECORE_CONTIGUOUS 1
#define MORECORE_CANNOT_TRIM
#define MALLOC_FAILURE_ACTION Asura_Wii_OutOfMem()

#define DEFAULT_MXFAST 64
#define DEFAULT_TRIM_THRESHOLD (256 * 1024)
#define DEFAULT_TOP_PAD (0)
#define DEFAULT_MMAP_THRESHOLD (256 * 1024)
#define DEFAULT_MMAP_MAX (0)
#define malloc_getpagesize (4096)

#define mALLOc malloc
#define fREe free
#define mEMALIGn memalign

Void_t *mALLOc(size_t);
void fREe(Void_t *);
Void_t *mEMALIGn(size_t, size_t);

/* Chunk representation */

struct malloc_chunk {
    INTERNAL_SIZE_T prev_size; /* size of the previous chunk (if free) */
    INTERNAL_SIZE_T size;      /* size in bytes, including overhead */
    struct malloc_chunk *fd;   /* double links, used only if free */
    struct malloc_chunk *bk;
};

typedef struct malloc_chunk *mchunkptr;

#define SIZE_SZ (sizeof(INTERNAL_SIZE_T))
#define MALLOC_ALIGNMENT (2 * SIZE_SZ)
#define MALLOC_ALIGN_MASK (MALLOC_ALIGNMENT - 1)

#define chunk2mem(p) ((Void_t *)((char *)(p) + 2 * SIZE_SZ))
#define mem2chunk(mem) ((mchunkptr)((char *)(mem) - 2 * SIZE_SZ))

#define MIN_CHUNK_SIZE (sizeof(struct malloc_chunk))
#define MINSIZE (CHUNK_SIZE_T)(((MIN_CHUNK_SIZE + MALLOC_ALIGN_MASK) & ~MALLOC_ALIGN_MASK))

#define aligned_OK(m) (((PTR_UINT)((m)) & (MALLOC_ALIGN_MASK)) == 0)

#define REQUEST_OUT_OF_RANGE(req) \
    ((CHUNK_SIZE_T)(req) >= (CHUNK_SIZE_T)(INTERNAL_SIZE_T)(-2 * MINSIZE))

#define request2size(req)                                \
    (((req) + SIZE_SZ + MALLOC_ALIGN_MASK < MINSIZE) ?   \
     MINSIZE :                                           \
     ((req) + SIZE_SZ + MALLOC_ALIGN_MASK) & ~MALLOC_ALIGN_MASK)

#define checked_request2size(req, sz) \
    if (REQUEST_OUT_OF_RANGE(req)) {  \
        MALLOC_FAILURE_ACTION;        \
        return 0;                     \
    }                                 \
    (sz) = request2size(req);

#define PREV_INUSE 0x1
#define prev_inuse(p) ((p)->size & PREV_INUSE)
#define IS_MMAPPED 0x2
#define chunk_is_mmapped(p) ((p)->size & IS_MMAPPED)
#define SIZE_BITS (PREV_INUSE | IS_MMAPPED)

#define chunk_at_offset(p, s) ((mchunkptr)(((char *)(p)) + (s)))

#define inuse_bit_at_offset(p, s) (((mchunkptr)(((char *)(p)) + (s)))->size & PREV_INUSE)
#define set_inuse_bit_at_offset(p, s) (((mchunkptr)(((char *)(p)) + (s)))->size |= PREV_INUSE)

#define chunksize(p) ((p)->size & ~(SIZE_BITS))
#define set_head_size(p, s) ((p)->size = (((p)->size & PREV_INUSE) | (s)))
#define set_head(p, s) ((p)->size = (s))
#define set_foot(p, s) (((mchunkptr)((char *)(p) + (s)))->prev_size = (s))

/* Bins */

typedef struct malloc_chunk *mbinptr;

#define bin_at(m, i) ((mbinptr)((char *)&((m)->bins[(i) << 1]) - (SIZE_SZ << 1)))
#define next_bin(b) ((mbinptr)((char *)(b) + (sizeof(mchunkptr) << 1)))
#define first(b) ((b)->fd)
#define last(b) ((b)->bk)

#define unlink(P, BK, FD) \
    {                     \
        FD = P->fd;       \
        BK = P->bk;       \
        FD->bk = BK;      \
        BK->fd = FD;      \
    }

#define NBINS 96
#define NSMALLBINS 32
#define SMALLBIN_WIDTH 8
#define MIN_LARGE_SIZE 256

#define in_smallbin_range(sz) ((CHUNK_SIZE_T)(sz) < (CHUNK_SIZE_T)MIN_LARGE_SIZE)
#define smallbin_index(sz) (((unsigned)(sz)) >> 3)

/* Large bins are sorted by size from this size up. */
#define FIRST_SORTED_BIN_SIZE MIN_LARGE_SIZE

/* Bin 1 holds recently freed and split-off chunks; top starts out there too. */
#define unsorted_chunks(M) (bin_at(M, 1))
#define initial_top(M) (unsorted_chunks(M))

#define BINMAPSHIFT 5
#define BITSPERMAP (1U << BINMAPSHIFT)
#define BINMAPSIZE (NBINS / BITSPERMAP)

#define idx2block(i) ((i) >> BINMAPSHIFT)
#define idx2bit(i) ((1U << ((i) & ((1U << BINMAPSHIFT) - 1))))

#define mark_bin(m, i) ((m)->binmap[idx2block(i)] |= idx2bit(i))

/* Fast bins */

typedef struct malloc_chunk *mfastbinptr;

#define fastbin_index(sz) ((((unsigned int)(sz)) >> 3) - 2)

#define MAX_FAST_SIZE 80
#define NFASTBINS (fastbin_index(request2size(MAX_FAST_SIZE)) + 1)

#define FASTBIN_CONSOLIDATION_THRESHOLD ((unsigned long)(DEFAULT_TRIM_THRESHOLD) >> 1)

/* Flags kept in the low bits of max_fast. */
#define ANYCHUNKS_BIT (1U)
#define have_anychunks(M) (((M)->max_fast & ANYCHUNKS_BIT))
#define set_anychunks(M) ((M)->max_fast |= ANYCHUNKS_BIT)

#define FASTCHUNKS_BIT (2U)
#define have_fastchunks(M) (((M)->max_fast & FASTCHUNKS_BIT))
#define set_fastchunks(M) ((M)->max_fast |= (FASTCHUNKS_BIT | ANYCHUNKS_BIT))
#define clear_fastchunks(M) ((M)->max_fast &= ~(FASTCHUNKS_BIT))

#define MORECORE_CONTIGUOUS_BIT (1U)
#define contiguous(M) (((M)->morecore_properties & MORECORE_CONTIGUOUS_BIT))
#define set_contiguous(M) ((M)->morecore_properties |= MORECORE_CONTIGUOUS_BIT)
#define set_noncontiguous(M) ((M)->morecore_properties &= ~MORECORE_CONTIGUOUS_BIT)

#define set_max_fast(M, s)                                           \
    (M)->max_fast = (((s) == 0) ? SMALLBIN_WIDTH : request2size(s)) | \
                    ((M)->max_fast & (FASTCHUNKS_BIT | ANYCHUNKS_BIT))

/* The allocator state */

struct malloc_state {
    INTERNAL_SIZE_T max_fast; /* the low bits hold the flags above */

    mfastbinptr fastbins[NFASTBINS];

    mchunkptr top;
    mchunkptr last_remainder;

    mchunkptr bins[NBINS * 2];

    unsigned int binmap[BINMAPSIZE + 1];

    CHUNK_SIZE_T trim_threshold;
    INTERNAL_SIZE_T top_pad;
    INTERNAL_SIZE_T mmap_threshold;

    int n_mmaps;
    int n_mmaps_max;
    int max_n_mmaps;

    unsigned int pagesize;

    unsigned int morecore_properties;

    INTERNAL_SIZE_T mmapped_mem;
    INTERNAL_SIZE_T sbrked_mem;
    INTERNAL_SIZE_T max_sbrked_mem;
    INTERNAL_SIZE_T max_mmapped_mem;
    INTERNAL_SIZE_T max_total_mem;
};

typedef struct malloc_state *mstate;

static struct malloc_state av_;

#define get_malloc_state() (&(av_))

static void malloc_consolidate(mstate);

/* The bin index of a large chunk size: the position of its highest set bit, refined by the next two bits. */
static int largebin_index(unsigned int sz)
{
    unsigned int x = sz >> SMALLBIN_WIDTH;
    unsigned int m;

    if (x >= 0x10000)
        return NBINS - 1;

    {
        unsigned int n = ((x - 0x100) >> 16) & 8;
        x <<= n;
        m = ((x - 0x1000) >> 16) & 4;
        n += m;
        x <<= m;
        m = ((x - 0x4000) >> 16) & 2;
        n += m;
        x = (x << m) >> 14;
        m = 13 - n + (x & ~(x >> 1));
    }

    return NSMALLBINS + (m << 2) + ((sz >> (m + 6)) & 3);
}

/* Sets up empty bins and the default parameters on first use. */
static void malloc_init_state(mstate av)
{
    int i;
    mbinptr bin;

    for (i = 1; i < NBINS; ++i) {
        bin = bin_at(av, i);
        bin->fd = bin->bk = bin;
    }

    av->top_pad = DEFAULT_TOP_PAD;
    av->n_mmaps_max = DEFAULT_MMAP_MAX;
    av->mmap_threshold = DEFAULT_MMAP_THRESHOLD;
    av->trim_threshold = DEFAULT_TRIM_THRESHOLD;

    set_contiguous(av);

    set_max_fast(av, DEFAULT_MXFAST);

    av->top = initial_top(av);
    av->pagesize = malloc_getpagesize;
}

/* Gets more memory from the heap when top cannot satisfy a request. */
static Void_t *sYSMALLOc(INTERNAL_SIZE_T nb, mstate av)
{
    mchunkptr old_top;
    INTERNAL_SIZE_T old_size;
    char *old_end;

    long size;
    char *brk;

    long correction;
    char *snd_brk;

    INTERNAL_SIZE_T front_misalign;
    INTERNAL_SIZE_T end_misalign;
    char *aligned_brk;

    mchunkptr p;
    mchunkptr remainder;
    CHUNK_SIZE_T remainder_size;

    CHUNK_SIZE_T sum;

    size_t pagemask = av->pagesize - 1;

    /* Free fast chunks may be enough: consolidate them and retry from scratch. */
    if (have_fastchunks(av)) {
        malloc_consolidate(av);
        return mALLOc(nb - MALLOC_ALIGN_MASK);
    }

    old_top = av->top;
    old_size = chunksize(old_top);
    old_end = (char *)(chunk_at_offset(old_top, old_size));

    brk = snd_brk = (char *)(MORECORE_FAILURE);

    size = nb + av->top_pad + MINSIZE;

    if (contiguous(av))
        size -= old_size;

    size = (size + pagemask) & ~pagemask;

    if (size > 0)
        brk = (char *)(MORECORE(size));

    if (brk != (char *)(MORECORE_FAILURE)) {
        av->sbrked_mem += size;

        if (brk == old_end && snd_brk == (char *)(MORECORE_FAILURE)) {
            set_head(old_top, (size + old_size) | PREV_INUSE);
        } else {
            front_misalign = 0;
            end_misalign = 0;
            correction = 0;
            aligned_brk = brk;

            /* A lower address than before means the heap is not contiguous after all. */
            if (contiguous(av) && old_size != 0 && brk < old_end) {
                set_noncontiguous(av);
            }

            if (contiguous(av)) {
                if (old_size != 0)
                    av->sbrked_mem += brk - old_end;

                front_misalign = (INTERNAL_SIZE_T)chunk2mem(brk) & MALLOC_ALIGN_MASK;
                if (front_misalign > 0) {
                    correction = MALLOC_ALIGNMENT - front_misalign;
                    aligned_brk += correction;
                }

                correction += old_size;

                end_misalign = (INTERNAL_SIZE_T)(brk + size + correction);
                correction += ((end_misalign + pagemask) & ~pagemask) - end_misalign;

                snd_brk = (char *)(MORECORE(correction));

                /* Without the correction, at least find out where the heap now ends. */
                if (snd_brk == (char *)(MORECORE_FAILURE)) {
                    correction = 0;
                    snd_brk = (char *)(MORECORE(0));
                    if (snd_brk != (char *)(MORECORE_FAILURE))
                        av->sbrked_mem += snd_brk - brk - size;
                } else if (snd_brk < brk) {
                    snd_brk = brk + size;
                    correction = 0;
                    set_noncontiguous(av);
                }
            } else {
                if (snd_brk == (char *)(MORECORE_FAILURE)) {
                    snd_brk = (char *)(MORECORE(0));
                    av->sbrked_mem += snd_brk - brk - size;
                }
            }

            if (snd_brk != (char *)(MORECORE_FAILURE)) {
                av->top = (mchunkptr)aligned_brk;
                set_head(av->top, (snd_brk - aligned_brk + correction) | PREV_INUSE);
                av->sbrked_mem += correction;

                /* Fence off the old top so nothing merges with space this heap does not own. */
                if (old_size != 0) {
                    old_size = (old_size - 3 * SIZE_SZ) & ~MALLOC_ALIGN_MASK;
                    set_head(old_top, old_size | PREV_INUSE);

                    chunk_at_offset(old_top, old_size)->size = SIZE_SZ | PREV_INUSE;

                    chunk_at_offset(old_top, old_size + SIZE_SZ)->size = SIZE_SZ | PREV_INUSE;

                    if (old_size >= MINSIZE) {
                        INTERNAL_SIZE_T tt = av->trim_threshold;
                        av->trim_threshold = (INTERNAL_SIZE_T)(-1);
                        fREe(chunk2mem(old_top));
                        av->trim_threshold = tt;
                    }
                }
            }
        }

        sum = av->sbrked_mem;
        if (sum > (CHUNK_SIZE_T)(av->max_sbrked_mem))
            av->max_sbrked_mem = sum;

        sum += av->mmapped_mem;
        if (sum > (CHUNK_SIZE_T)(av->max_total_mem))
            av->max_total_mem = sum;

        p = av->top;
        size = chunksize(p);

        if ((CHUNK_SIZE_T)(size) >= (CHUNK_SIZE_T)(nb + MINSIZE)) {
            remainder_size = size - nb;
            remainder = chunk_at_offset(p, nb);
            av->top = remainder;
            set_head(p, nb | PREV_INUSE);
            set_head(remainder, remainder_size | PREV_INUSE);
            return chunk2mem(p);
        }
    }

    MALLOC_FAILURE_ACTION;
    return 0;
}

Void_t *mALLOc(size_t bytes)
{
    mstate av = get_malloc_state();

    INTERNAL_SIZE_T nb;
    unsigned int idx;
    mbinptr bin;
    mfastbinptr *fb;

    mchunkptr victim;
    INTERNAL_SIZE_T size;
    int victim_index;

    mchunkptr remainder;
    CHUNK_SIZE_T remainder_size;

    unsigned int block;
    unsigned int bit;
    unsigned int map;

    mchunkptr fwd;
    mchunkptr bck;

    checked_request2size(bytes, nb);

    /* Nothing has been freed yet: only top can serve the request. */
    if (!have_anychunks(av)) {
        if (av->max_fast == 0)
            malloc_consolidate(av);
        goto use_top;
    }

    if ((CHUNK_SIZE_T)(nb) <= (CHUNK_SIZE_T)(av->max_fast)) {
        fb = &(av->fastbins[(fastbin_index(nb))]);
        if ((victim = *fb) != 0) {
            *fb = victim->fd;
            return chunk2mem(victim);
        }
    }

    if (in_smallbin_range(nb)) {
        idx = smallbin_index(nb);
        bin = bin_at(av, idx);

        if ((victim = last(bin)) != bin) {
            bck = victim->bk;
            set_inuse_bit_at_offset(victim, nb);
            bin->bk = bck;
            bck->fd = bin;
            return chunk2mem(victim);
        }
    } else {
        idx = largebin_index(nb);
        if (have_fastchunks(av))
            malloc_consolidate(av);
    }

    /* Sort the recently freed chunks into bins, taking an exact fit or the last remainder on the way. */
    while ((victim = unsorted_chunks(av)->bk) != unsorted_chunks(av)) {
        bck = victim->bk;
        size = chunksize(victim);

        if (in_smallbin_range(nb) &&
            bck == unsorted_chunks(av) &&
            victim == av->last_remainder &&
            (CHUNK_SIZE_T)(size) > (CHUNK_SIZE_T)(nb + MINSIZE)) {

            remainder_size = size - nb;
            remainder = chunk_at_offset(victim, nb);
            unsorted_chunks(av)->bk = unsorted_chunks(av)->fd = remainder;
            av->last_remainder = remainder;
            remainder->bk = remainder->fd = unsorted_chunks(av);

            set_head(victim, nb | PREV_INUSE);
            set_head(remainder, remainder_size | PREV_INUSE);
            set_foot(remainder, remainder_size);

            return chunk2mem(victim);
        }

        unsorted_chunks(av)->bk = bck;
        bck->fd = unsorted_chunks(av);

        if (size == nb) {
            set_inuse_bit_at_offset(victim, size);
            return chunk2mem(victim);
        }

        if (in_smallbin_range(size)) {
            victim_index = smallbin_index(size);
            bck = bin_at(av, victim_index);
            fwd = bck->fd;
        } else {
            victim_index = largebin_index(size);
            bck = bin_at(av, victim_index);
            fwd = bck->fd;

            if (fwd != bck) {
                /* Smaller than the smallest goes at the end. */
                if ((CHUNK_SIZE_T)(size) < (CHUNK_SIZE_T)(bck->bk->size)) {
                    fwd = bck;
                    bck = bck->bk;
                } else if ((CHUNK_SIZE_T)(size) >= (CHUNK_SIZE_T)(FIRST_SORTED_BIN_SIZE)) {
                    size |= PREV_INUSE;
                    while ((CHUNK_SIZE_T)(size) < (CHUNK_SIZE_T)(fwd->size))
                        fwd = fwd->fd;
                    bck = fwd->bk;
                }
            }
        }

        mark_bin(av, victim_index);
        victim->bk = bck;
        victim->fd = fwd;
        fwd->bk = victim;
        bck->fd = victim;
    }

    /* A large request takes the smallest chunk in its own bin that fits. */
    if (!in_smallbin_range(nb)) {
        bin = bin_at(av, idx);

        for (victim = last(bin); victim != bin; victim = victim->bk) {
            size = chunksize(victim);

            if ((CHUNK_SIZE_T)(size) >= (CHUNK_SIZE_T)(nb)) {
                remainder_size = size - nb;
                unlink(victim, bck, fwd);

                if (remainder_size < MINSIZE) {
                    set_inuse_bit_at_offset(victim, size);
                    return chunk2mem(victim);
                } else {
                    remainder = chunk_at_offset(victim, nb);
                    unsorted_chunks(av)->bk = unsorted_chunks(av)->fd = remainder;
                    remainder->bk = remainder->fd = unsorted_chunks(av);
                    set_head(victim, nb | PREV_INUSE);
                    set_head(remainder, remainder_size | PREV_INUSE);
                    set_foot(remainder, remainder_size);
                    return chunk2mem(victim);
                }
            }
        }
    }

    /* Otherwise search the bin map for the next non-empty bin of larger chunks. */
    ++idx;
    bin = bin_at(av, idx);
    block = idx2block(idx);
    map = av->binmap[block];
    bit = idx2bit(idx);

    for (;;) {
        if (bit > map || bit == 0) {
            do {
                if (++block >= BINMAPSIZE)
                    goto use_top;
            } while ((map = av->binmap[block]) == 0);

            bin = bin_at(av, (block << BINMAPSHIFT));
            bit = 1;
        }

        while ((bit & map) == 0) {
            bin = next_bin(bin);
            bit <<= 1;
        }

        victim = last(bin);

        /* An empty bin: clear its bit and keep looking. */
        if (victim == bin) {
            av->binmap[block] = map &= ~bit;
            bin = next_bin(bin);
            bit <<= 1;
        } else {
            size = chunksize(victim);

            remainder_size = size - nb;

            bck = victim->bk;
            bin->bk = bck;
            bck->fd = bin;

            if (remainder_size < MINSIZE) {
                set_inuse_bit_at_offset(victim, size);
                return chunk2mem(victim);
            } else {
                remainder = chunk_at_offset(victim, nb);

                unsorted_chunks(av)->bk = unsorted_chunks(av)->fd = remainder;
                remainder->bk = remainder->fd = unsorted_chunks(av);
                if (in_smallbin_range(nb))
                    av->last_remainder = remainder;

                set_head(victim, nb | PREV_INUSE);
                set_head(remainder, remainder_size | PREV_INUSE);
                set_foot(remainder, remainder_size);
                return chunk2mem(victim);
            }
        }
    }

use_top:
    victim = av->top;
    size = chunksize(victim);

    if ((CHUNK_SIZE_T)(size) >= (CHUNK_SIZE_T)(nb + MINSIZE)) {
        remainder_size = size - nb;
        remainder = chunk_at_offset(victim, nb);
        av->top = remainder;
        set_head(victim, nb | PREV_INUSE);
        set_head(remainder, remainder_size | PREV_INUSE);

        return chunk2mem(victim);
    }

    return sYSMALLOc(nb, av);
}

void fREe(Void_t *mem)
{
    mstate av = get_malloc_state();

    mchunkptr p;
    INTERNAL_SIZE_T size;
    mfastbinptr *fb;
    mchunkptr nextchunk;
    INTERNAL_SIZE_T nextsize;
    int nextinuse;
    INTERNAL_SIZE_T prevsize;
    mchunkptr bck;
    mchunkptr fwd;

    if (mem != 0) {
        p = mem2chunk(mem);
        size = chunksize(p);

        /* Small chunks go onto a fast bin to be reused as they are. */
        if ((CHUNK_SIZE_T)(size) <= (CHUNK_SIZE_T)(av->max_fast)) {
            set_fastchunks(av);
            fb = &(av->fastbins[fastbin_index(size)]);
            p->fd = *fb;
            *fb = p;
        } else if (!chunk_is_mmapped(p)) {
            set_anychunks(av);

            nextchunk = chunk_at_offset(p, size);
            nextsize = chunksize(nextchunk);

            if (!prev_inuse(p)) {
                prevsize = p->prev_size;
                size += prevsize;
                p = chunk_at_offset(p, -((long)prevsize));
                unlink(p, bck, fwd);
            }

            if (nextchunk != av->top) {
                nextinuse = inuse_bit_at_offset(nextchunk, nextsize);
                set_head(nextchunk, nextsize);

                if (!nextinuse) {
                    unlink(nextchunk, bck, fwd);
                    size += nextsize;
                }

                bck = unsorted_chunks(av);
                fwd = bck->fd;
                p->bk = bck;
                p->fd = fwd;
                bck->fd = p;
                fwd->bk = p;

                set_head(p, size | PREV_INUSE);
                set_foot(p, size);
            } else {
                size += nextsize;
                set_head(p, size | PREV_INUSE);
                av->top = p;
            }

            /* After a large free, merge the fast bins back so the free space is seen whole. */
            if ((CHUNK_SIZE_T)(size) >= FASTBIN_CONSOLIDATION_THRESHOLD) {
                if (have_fastchunks(av))
                    malloc_consolidate(av);
            }
        }
    }
}

/* Merges every chunk on the fast bins with its free neighbours into the unsorted bin; the first call initialises. */
static void malloc_consolidate(mstate av)
{
    mfastbinptr *fb;
    mfastbinptr *maxfb;
    mchunkptr p;
    mchunkptr nextp;
    mchunkptr unsorted_bin;
    mchunkptr first_unsorted;

    mchunkptr nextchunk;
    INTERNAL_SIZE_T size;
    INTERNAL_SIZE_T nextsize;
    INTERNAL_SIZE_T prevsize;
    int nextinuse;
    mchunkptr bck;
    mchunkptr fwd;

    if (av->max_fast != 0) {
        clear_fastchunks(av);

        unsorted_bin = unsorted_chunks(av);

        maxfb = &(av->fastbins[fastbin_index(av->max_fast)]);
        fb = &(av->fastbins[0]);
        do {
            if ((p = *fb) != 0) {
                *fb = 0;

                do {
                    nextp = p->fd;

                    size = p->size & ~PREV_INUSE;
                    nextchunk = chunk_at_offset(p, size);
                    nextsize = chunksize(nextchunk);

                    if (!prev_inuse(p)) {
                        prevsize = p->prev_size;
                        size += prevsize;
                        p = chunk_at_offset(p, -((long)prevsize));
                        unlink(p, bck, fwd);
                    }

                    if (nextchunk != av->top) {
                        nextinuse = inuse_bit_at_offset(nextchunk, nextsize);
                        set_head(nextchunk, nextsize);

                        if (!nextinuse) {
                            size += nextsize;
                            unlink(nextchunk, bck, fwd);
                        }

                        first_unsorted = unsorted_bin->fd;
                        unsorted_bin->fd = p;
                        first_unsorted->bk = p;

                        set_head(p, size | PREV_INUSE);
                        p->bk = unsorted_bin;
                        p->fd = first_unsorted;
                        set_foot(p, size);
                    } else {
                        size += nextsize;
                        set_head(p, size | PREV_INUSE);
                        av->top = p;
                    }

                } while ((p = nextp) != 0);
            }
        } while (fb++ != maxfb);
    } else {
        malloc_init_state(av);
    }
}

Void_t *mEMALIGn(size_t alignment, size_t bytes)
{
    INTERNAL_SIZE_T nb;
    char *m;
    mchunkptr p;
    char *brk;
    mchunkptr newp;
    INTERNAL_SIZE_T newsize;
    INTERNAL_SIZE_T leadsize;
    mchunkptr remainder;
    CHUNK_SIZE_T remainder_size;
    INTERNAL_SIZE_T size;

    /* Malloc already aligns this much. */
    if (alignment <= MALLOC_ALIGNMENT)
        return mALLOc(bytes);

    if (alignment < MINSIZE)
        alignment = MINSIZE;

    /* Round the alignment up to a power of two. */
    if ((alignment & (alignment - 1)) != 0) {
        size_t a = MALLOC_ALIGNMENT * 2;
        while ((CHUNK_SIZE_T)a < (CHUNK_SIZE_T)alignment)
            a <<= 1;
        alignment = a;
    }

    checked_request2size(bytes, nb);

    /* Over-allocate, then give back the space before and after the aligned chunk. */
    m = (char *)(mALLOc(nb + alignment + MINSIZE));

    if (m == 0)
        return 0;

    p = mem2chunk(m);

    if ((((PTR_UINT)(m)) % alignment) != 0) {
        brk = (char *)mem2chunk((PTR_UINT)(((PTR_UINT)(m + alignment - 1)) & -((signed long)alignment)));
        if ((CHUNK_SIZE_T)(brk - (char *)(p)) < MINSIZE)
            brk += alignment;

        newp = (mchunkptr)brk;
        leadsize = brk - (char *)(p);
        newsize = chunksize(p) - leadsize;

        if (chunk_is_mmapped(p)) {
            newp->prev_size = p->prev_size + leadsize;
            set_head(newp, newsize | IS_MMAPPED);
            return chunk2mem(newp);
        }

        set_head(newp, newsize | PREV_INUSE);
        set_inuse_bit_at_offset(newp, newsize);
        set_head_size(p, leadsize);
        fREe(chunk2mem(p));
        p = newp;
    }

    if (!chunk_is_mmapped(p)) {
        size = chunksize(p);
        if ((CHUNK_SIZE_T)(size) > (CHUNK_SIZE_T)(nb + MINSIZE)) {
            remainder_size = size - nb;
            remainder = chunk_at_offset(p, nb);
            set_head(remainder, remainder_size | PREV_INUSE);
            set_head_size(p, nb);
            fREe(chunk2mem(remainder));
        }
    }

    return chunk2mem(p);
}
