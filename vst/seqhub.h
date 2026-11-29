/* =============================================================================
 * seqhub.h - the sequencer hub of the lunarscraper Force plugins (Matrix, Euclidier, DrumGen, V-Filter, ...).
 *
 * Every sequencer plugin publishes what it plays into one shared memory file, /dev/shm/forcehub-seq
 * (/tmp/forcehub-seq where there is no /dev/shm; SEQHUB_PATH moves it, offline tests): a header and SEQHUB_SLOTS slots, one per plugin instance. Matrix
 * reads all slots and shows every lane on the Force's pads and on the iPad. Phase 1: display only - the
 * plugins write, nobody writes back.
 *
 *   slot      owner token, heartbeat (CLOCK_MONOTONIC ms), write counter (odd while being written)
 *             name, kind (DRUM: lanes x steps, MONO: one lane with notes + two modulation rows), colour,
 *             running, bpm, number of lanes; per lane name, length, position (-1 = none), channel, note, mute;
 *             per lane and step velocity (0 = off) and note; for MONO two rows of 0..127 (e.g. vowel, level)
 *
 * Writers: SeqHubWriter::open() claims a free slot (owner 0, or a heartbeat older than SEQHUB_STALE_MS: a
 * crashed or closed plugin), draft() is the plugin's own copy, commit() copies it into the slot when it
 * changed (or every 200 ms for the heartbeat) - from any one thread, also the audio thread: no locks, no
 * allocation, no system calls but clock_gettime. close() frees the slot.
 * Readers: SeqHubReader::read(i, out) copies a live slot and checks the write counter before and after, so a
 * half-written slot is never seen.
 * Plain POSIX (open/ftruncate/mmap), no dependencies. The same file is copied into every plugin repo: keep
 * the copies identical (SEQHUB_VERSION).
 * ========================================================================== */
#ifndef SEQHUB_H
#define SEQHUB_H
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define SEQHUB_VERSION 1u
#define SEQHUB_MAGIC 0x31534846u   /* "FHS1" */
#define SEQHUB_SLOTS 16
#define SEQHUB_LANES 16
#define SEQHUB_STEPS 64
#define SEQHUB_STALE_MS 2000u

enum { SEQHUB_DRUM = 1, SEQHUB_MONO = 2 };

struct SeqHubLane {
    char name[8];
    int8_t pos;          /* step playing now, -1 = none (stopped, lane off) */
    uint8_t len;         /* 1..SEQHUB_STEPS */
    uint8_t ch, note;    /* MIDI channel 1..16 (0 = unknown), the lane's note (drum lanes) */
    uint8_t mute, spare[3];
};

/* what a plugin writes; the slot carries it plus the bookkeeping */
struct SeqHubData {
    char name[16];
    uint8_t kind, nlanes, running, spare;
    uint8_t rgb[3], spare2;
    float bpm;
    uint32_t rev;                                 /* reader hint: bumped by commit() when anything changed */
    SeqHubLane lane[SEQHUB_LANES];
    uint8_t vel[SEQHUB_LANES][SEQHUB_STEPS];
    uint8_t note[SEQHUB_LANES][SEQHUB_STEPS];
    uint8_t aux[2][SEQHUB_STEPS];                 /* MONO: two modulation rows 0..127 */
};

struct SeqHubSlot {
    uint32_t owner, wseq;
    uint64_t beat_ms;
    SeqHubData d;
};

struct SeqHubShm {
    uint32_t magic, version, size, nslots;
    SeqHubSlot slot[SEQHUB_SLOTS];
};

static inline uint64_t seqhub_now_ms() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

/* map the shared file (created on first use); nullptr if that fails */
static inline SeqHubShm *seqhub_map() {
    const char *path = getenv("SEQHUB_PATH");
    int fd;
    if (path && *path) fd = ::open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0666);
    else {   /* /dev/shm (RAM); a system without it: /tmp, the same for every plugin */
        fd = ::open("/dev/shm/forcehub-seq", O_RDWR | O_CREAT | O_CLOEXEC, 0666);
        if (fd < 0) fd = ::open("/tmp/forcehub-seq", O_RDWR | O_CREAT | O_CLOEXEC, 0666);
    }
    if (fd < 0) return nullptr;
    fchmod(fd, 0666);
    struct stat st;
    if (fstat(fd, &st) != 0 || ((size_t)st.st_size < sizeof(SeqHubShm) && ftruncate(fd, sizeof(SeqHubShm)) != 0)) {
        ::close(fd);
        return nullptr;
    }
    void *p = mmap(nullptr, sizeof(SeqHubShm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    ::close(fd);
    if (p == MAP_FAILED) return nullptr;
    SeqHubShm *h = (SeqHubShm *)p;
    uint32_t m = __atomic_load_n(&h->magic, __ATOMIC_ACQUIRE);
    if (m == 0) {   /* a new file (all zero): the header; two first users write the same values */
        h->version = SEQHUB_VERSION; h->size = sizeof(SeqHubShm); h->nslots = SEQHUB_SLOTS;
        __atomic_store_n(&h->magic, SEQHUB_MAGIC, __ATOMIC_RELEASE);
    } else if (m != SEQHUB_MAGIC || h->version != SEQHUB_VERSION || h->size != sizeof(SeqHubShm)) {
        munmap(p, sizeof(SeqHubShm));   /* another layout: not ours to touch */
        return nullptr;
    }
    return h;
}

class SeqHubWriter {
public:
    /* claim a slot; false = no hub (no /dev/shm, all slots taken) - the plugin just runs without */
    bool open(const char *name, int kind, uint8_t r, uint8_t g, uint8_t b) {
        if (!h_) h_ = seqhub_map();
        if (!h_) return false;
        std::memset(&draft_, 0, sizeof draft_);
        std::strncpy(draft_.name, name, sizeof draft_.name - 1);
        draft_.kind = (uint8_t)kind;
        draft_.rgb[0] = r; draft_.rgb[1] = g; draft_.rgb[2] = b;
        for (int l = 0; l < SEQHUB_LANES; l++) { draft_.lane[l].pos = -1; draft_.lane[l].len = 16; }
        token_ = ((uint32_t)(uintptr_t)this ^ (uint32_t)seqhub_now_ms() ^ (uint32_t)getpid() * 2654435761u) | 1u;
        return claim();
    }
    SeqHubData &draft() { return draft_; }
    bool active() const { return slot_ >= 0; }
    int slot() const { return slot_; }
    /* copy the draft into the slot if it changed, the heartbeat every 200 ms; re-claims a lost slot */
    void commit() {
        if (!h_) return;
        const uint64_t now = seqhub_now_ms();
        if (slot_ < 0 || __atomic_load_n(&h_->slot[slot_].owner, __ATOMIC_ACQUIRE) != token_) {
            if (now - last_try_ < 1000) return;
            last_try_ = now;
            if (!claim()) return;
            written_ = false;
        }
        SeqHubSlot &s = h_->slot[slot_];
        const bool changed = !written_ || std::memcmp(&draft_, &last_, sizeof draft_) != 0;
        if (changed) {
            draft_.rev = last_.rev + 1;
            uint32_t q = s.wseq;
            if (q & 1) q++;
            __atomic_store_n(&s.wseq, q + 1, __ATOMIC_RELAXED);   /* odd: being written */
            __atomic_thread_fence(__ATOMIC_RELEASE);
            std::memcpy(&s.d, &draft_, sizeof draft_);
            __atomic_store_n(&s.wseq, q + 2, __ATOMIC_RELEASE);
            last_ = draft_;
            written_ = true;
        }
        if (changed || now - last_beat_ >= 200) {
            __atomic_store_n(&s.beat_ms, now, __ATOMIC_RELEASE);
            last_beat_ = now;
        }
    }
    void close() {
        if (h_ && slot_ >= 0) {
            uint32_t t = token_;
            __atomic_compare_exchange_n(&h_->slot[slot_].owner, &t, 0u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
        }
        slot_ = -1;
    }
    ~SeqHubWriter() { close(); }

private:
    bool claim() {
        const uint64_t now = seqhub_now_ms();
        for (int i = 0; i < SEQHUB_SLOTS; i++) {
            SeqHubSlot &s = h_->slot[i];
            uint32_t cur = __atomic_load_n(&s.owner, __ATOMIC_ACQUIRE);
            if (cur && now - __atomic_load_n(&s.beat_ms, __ATOMIC_ACQUIRE) < SEQHUB_STALE_MS) continue;
            if (!__atomic_compare_exchange_n(&s.owner, &cur, token_, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) continue;
            /* empty it: until our first commit nobody may see the previous owner's data under our name */
            uint32_t q = s.wseq;
            if (q & 1) q++;                                       /* a writer died mid-write */
            __atomic_store_n(&s.wseq, q + 1, __ATOMIC_RELAXED);
            __atomic_thread_fence(__ATOMIC_RELEASE);
            s.d.nlanes = 0; s.d.name[0] = 0;
            __atomic_store_n(&s.wseq, q + 2, __ATOMIC_RELEASE);
            __atomic_store_n(&s.beat_ms, now, __ATOMIC_RELEASE);
            slot_ = i;
            written_ = false;
            last_beat_ = 0;
            return true;
        }
        slot_ = -1;
        return false;
    }
    SeqHubShm *h_ = nullptr;
    int slot_ = -1;
    uint32_t token_ = 0;
    uint64_t last_try_ = 0, last_beat_ = 0;
    bool written_ = false;
    SeqHubData draft_{}, last_{};
};

class SeqHubReader {
public:
    bool open() { if (!h_) h_ = seqhub_map(); return h_ != nullptr; }
    /* a live slot (owned, fresh heartbeat), copied consistently; false = empty, stale or busy */
    bool read(int i, SeqHubData &out, uint32_t *owner = nullptr) const {
        if (!h_ || i < 0 || i >= SEQHUB_SLOTS) return false;
        const SeqHubSlot &s = h_->slot[i];
        const uint32_t own = __atomic_load_n(&s.owner, __ATOMIC_ACQUIRE);
        if (!own || seqhub_now_ms() - __atomic_load_n(&s.beat_ms, __ATOMIC_ACQUIRE) >= SEQHUB_STALE_MS) return false;
        for (int tries = 0; tries < 4; tries++) {
            const uint32_t a = __atomic_load_n(&s.wseq, __ATOMIC_ACQUIRE);
            if (a & 1) continue;
            std::memcpy(&out, (const void *)&s.d, sizeof out);
            __atomic_thread_fence(__ATOMIC_ACQUIRE);
            if (__atomic_load_n(&s.wseq, __ATOMIC_RELAXED) != a) continue;
            if (!out.name[0] || out.nlanes == 0) return false;   /* claimed, nothing written yet */
            out.name[sizeof out.name - 1] = 0;
            if (out.nlanes > SEQHUB_LANES) out.nlanes = SEQHUB_LANES;
            if (owner) *owner = own;
            return true;
        }
        return false;
    }
    ~SeqHubReader() { if (h_) munmap(h_, sizeof(SeqHubShm)); }

private:
    SeqHubShm *h_ = nullptr;
};

#endif
