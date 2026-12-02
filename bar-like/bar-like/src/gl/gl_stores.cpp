/**
 * @file gl_stores.cpp
 * This file keeps the large buffers of OpenGL that shader programs read as blocks in step
 * with the buffers the renderer holds for them on the card. Such a buffer, the store of the
 * transforms of all units for one, is far too large to be copied for every draw or every
 * frame, and only a small part of it changes between two draws. So the renderer keeps one
 * buffer on the card for it, and the layer records, ahead of each draw that reads the
 * buffer, a write for every part that changed since the card was last told. The writes are
 * items of the frame, replayed in order with the draws.
 *
 * The buffer is cut into pieces, and a piece that a call wrote is stale until a draw reads
 * it. A buffer that is mapped for writing and need not be flushed changes without a call;
 * the layer keeps a copy of what the card holds of it and finds the changed pieces by
 * comparing, at the moments gl_store_feed names. 01-12-2026
 */

#include <algorithm>
#include <atomic>
#include <cstring>

#include "gl_layer/gl_shaded.h"

namespace {

/* The bytes of one piece. A write to the card covers whole pieces, so a small piece keeps
the writes small and a large one keeps the lists short. 01-12-2026 */
const size_t PIECE = 4096;

/* It grows with every call of gl_store_note_sync. 01-12-2026 */
uint64_t syncs = 1;

size_t pieces_of(size_t bytes) {
    return (bytes + PIECE - 1) / PIECE;
}

/* Answers whether the caller can change the bytes of a buffer without a call that tells.
01-12-2026 */
bool changes_unseen(const gl_buffer_t &buffer) {
    return buffer.mapped && (buffer.map_access & GL_MAP_WRITE_BIT)
            && !(buffer.map_access & GL_MAP_FLUSH_EXPLICIT_BIT);
}

/* Makes what the layer knows of a buffer on the card that holds nothing yet. 01-12-2026 */
std::shared_ptr<gl_store_t> make_store(size_t bytes) {
    static std::atomic<uint64_t> stores = 0;
    auto named = std::make_shared<gl_frame_store_t>();
    named->serial = ++stores;
    named->size = bytes;
    auto store = std::make_shared<gl_store_t>();
    store->named = named;
    store->stale.assign(pieces_of(bytes), 1);
    store->compared.assign(pieces_of(bytes), 0);
    return store;
}

/* Marks as stale the pieces among `first` to `last` that differ from the copy of what the
card holds, unless they were compared at this moment already. The copy is made the first time,
and every piece is stale then, because the card may lack what was written before.
01-12-2026 */
void compare_pieces(const gl_buffer_t &buffer, gl_store_t *store, size_t first, size_t last) {
    if (store->shadow.empty()) {
        store->shadow.assign(buffer.data.size(), 0);
        std::fill(store->stale.begin(), store->stale.end(), 1);
    }
    const uint64_t moment = syncs + buffer.binds;
    for (size_t piece = first; piece <= last; piece++) {
        if (store->stale[piece] || store->compared[piece] == moment)
            continue;
        const size_t begin = piece * PIECE;
        const size_t bytes = std::min(PIECE, buffer.data.size() - begin);
        store->stale[piece] = memcmp(buffer.data.data() + begin, store->shadow.data() + begin,
                bytes) != 0;
        store->compared[piece] = moment;
    }
}

/* Appends to the frame under way a write of the bytes of the pieces `first` to `last`, as
the buffer holds them now. 01-12-2026 */
void record_write(const gl_buffer_t &buffer, gl_store_t *store, size_t first, size_t last) {
    const size_t begin = first * PIECE;
    const size_t bytes = std::min((last + 1) * PIECE, buffer.data.size()) - begin;
    if (!store->shadow.empty())
        memcpy(store->shadow.data() + begin, buffer.data.data() + begin, bytes);
    auto write = std::make_shared<gl_frame_write_t>();
    write->store = store->named;
    write->offset = begin;
    write->data = {gl_bytes_new(buffer.data.data() + begin, bytes), 0, (uint32_t)bytes};
    gl_frame_item_t item;
    item.kind = GL_FRAME_WRITE;
    item.write = std::move(write);
    gl_frame_recording().items.push_back(std::move(item));
    gl_frame_stats_t &stats = gl_frame_recording_stats();
    stats.store_writes++;
    stats.store_bytes += bytes;
}

/* Records a write for every run of stale pieces among `first` to `last`, which are fresh
afterwards. 01-12-2026 */
void record_stale(const gl_buffer_t &buffer, gl_store_t *store, size_t first, size_t last) {
    for (size_t piece = first; piece <= last; piece++) {
        if (!store->stale[piece])
            continue;
        size_t end = piece;
        while (end < last && store->stale[end + 1])
            end++;
        record_write(buffer, store, piece, end);
        std::fill(store->stale.begin() + piece, store->stale.begin() + end + 1, 0);
        piece = end;
    }
}

} // namespace

void gl_store_note_write(gl_buffer_t *buffer, size_t begin, size_t size) {
    if (!buffer->store || size == 0 || begin >= buffer->data.size())
        return;
    const size_t last = std::min(begin + size, buffer->data.size()) - 1;
    std::fill(buffer->store->stale.begin() + begin / PIECE,
            buffer->store->stale.begin() + last / PIECE + 1, 1);
}

void gl_store_note_unmap(gl_buffer_t *buffer) {
    gl_store_t *store = buffer->store.get();
    const size_t begin = (size_t)buffer->map_offset;
    const size_t size = (size_t)buffer->map_length;
    if (!store || size == 0 || begin + size > buffer->data.size())
        return;
    if (store->shadow.empty()) {
        gl_store_note_write(buffer, begin, size);
        return;
    }
    /* The moment of a comparing is counted from 1, so no piece counts as compared already.
    01-12-2026 */
    std::fill(store->compared.begin(), store->compared.end(), 0);
    compare_pieces(*buffer, store, begin / PIECE, (begin + size - 1) / PIECE);
}

void gl_store_note_new(gl_buffer_t *buffer) {
    if (!buffer->store)
        return;
    if (buffer->store->named->size != buffer->data.size()) {
        buffer->store = nullptr;
        return;
    }
    std::fill(buffer->store->stale.begin(), buffer->store->stale.end(), 1);
}

void gl_store_note_sync() {
    syncs++;
}

bool gl_store_feed(gl_buffer_t *buffer, size_t begin, size_t size, gl_frame_block_t *block) {
    if (!buffer || size == 0 || begin + size > buffer->data.size())
        return false;
    if (!buffer->store)
        buffer->store = make_store(buffer->data.size());
    const size_t first = begin / PIECE;
    const size_t last = (begin + size - 1) / PIECE;
    if (changes_unseen(*buffer))
        compare_pieces(*buffer, buffer->store.get(), first, last);
    record_stale(*buffer, buffer->store.get(), first, last);
    block->store = buffer->store->named;
    block->store_offset = begin;
    block->store_size = size;
    return true;
}
