/* NOLINT(build/header_guard) */
/* Copyright 2026 Google Inc. All Rights Reserved.

   Distributed under MIT license.
   See file LICENSE for detail or copy at https://opensource.org/licenses/MIT
*/

/* Fast command loop; included by decode.c for 64-bit little-endian targets.

   It decodes only complete, "boring" commands, with the whole decoder state
   held in registers. Anything rare (block switch, dictionary reference, end of
   ring-buffer, end of input) is handed over to the generic state machine in
   ProcessCommandsInternal, which remains the reference implementation. */

/* Tells where ProcessCommandsInternal has to resume. */
typedef enum {
  FAST_LOOP_COMMAND_BEGIN,          /* nothing is consumed */
  FAST_LOOP_COMMAND_INNER,          /* |*insert_length| literals to go */
  FAST_LOOP_POST_DECODE_LITERALS,   /* distance is not decoded yet */
  FAST_LOOP_POST_DECODE_DISTANCE,   /* distance is decoded, nothing copied */
  FAST_LOOP_METABLOCK_DONE
} FastLoopExit;

/* Branchless refill: 56..63 bits are available afterwards. Reads 8 bytes, and
   advances by at most 7. Only the lowest byte of |bit_pos| is meaningful; this
   way HuffmanCode could be subtracted as a whole. */
#define FAST_REFILL() {                                          \
  val |= BROTLI_UNALIGNED_LOAD64LE(next_in) << (bit_pos & 63u);  \
  next_in += 7;                                                  \
  next_in -= (bit_pos >> 3) & 7u;                                \
  bit_pos |= 56;                                                 \
}

#define FAST_DROP(N) { val >>= ((N) & 63u); bit_pos -= (N); }

/* Decodes symbol. |E| gets a table entry: length in bits 0..7, value in bits
   16..31. Consumes up to 15 bits. */
#define FAST_READ_SYMBOL(E, TABLE) \
  FAST_READ_SYMBOL_AT(E, (TABLE) + (val & HUFFMAN_TABLE_MASK))
#define FAST_READ_SYMBOL_AT(E, ENTRY) {                                 \
  const HuffmanCode* table_ = (ENTRY);                                  \
  E = BrotliUnalignedRead32(table_);                                    \
  if (BROTLI_PREDICT_FALSE((E & 0xFF) > HUFFMAN_TABLE_BITS)) {          \
    const brotli_reg_t nbits_ = (E & 0xFF) - HUFFMAN_TABLE_BITS;        \
    FAST_DROP(HUFFMAN_TABLE_BITS);                                      \
    table_ += (E >> 16) + (val & BitMask(nbits_));                      \
    E = BrotliUnalignedRead32(table_);                                  \
  }                                                                     \
  FAST_DROP((brotli_reg_t)E);                                           \
}

static BROTLI_INLINE void FastCopy16(uint8_t* dst, const uint8_t* src) {
#if defined(BROTLI_TARGET_NEON)
  vst1q_u8(dst, vld1q_u8(src));
#else
  uint64_t a = BrotliUnalignedRead64(src);
  uint64_t b = BrotliUnalignedRead64(src + 8);
  BrotliUnalignedWrite64(dst, a);
  BrotliUnalignedWrite64(dst + 8, b);
#endif
}

/* Copies |len| > 0 bytes from |dst - distance|, regions may overlap. Writes up
   to 15 bytes past the end: distance never exceeds window size - 16, so those
   bytes are never referenced. */
static BROTLI_INLINE void FastCopyMatch(
    uint8_t* dst, const uint8_t* src, size_t distance, size_t len) {
  uint8_t* const end = dst + len;
  if (BROTLI_PREDICT_TRUE(distance >= 16)) {
    FastCopy16(dst, src);
    if (len > 16) {
      do {
        dst += 16;
        src += 16;
        FastCopy16(dst, src);
      } while (dst + 16 < end);
    }
    return;
  }
#if defined(BROTLI_TARGET_NEON) && defined(BROTLI_TARGET_ARMV8_64)
  {
    /* Replicate pattern to the whole vector; step is the largest multiple of
       distance, that does not exceed 16. */
    const uint8x16_t pattern =
        vqtbl1q_u8(vld1q_u8(src), vld1q_u8(kOverlapShuffle[distance]));
    const size_t step = kOverlapStep[distance];
    do {
      vst1q_u8(dst, pattern);
      dst += step;
    } while (dst < end);
  }
#else
  do {
    *dst++ = *src++;
  } while (dst < end);
#endif
}

/* Only the plain RFC 7932 dictionary is served by the fast loop. */
static BROTLI_INLINE BROTLI_BOOL HasOnlyBuiltInDictionary(
    const BrotliDecoderState* s) {
  const BrotliSharedDictionary* d = s->dictionary;
  return TO_BROTLI_BOOL(!s->compound_dictionary && !d->context_based &&
      d->num_dictionaries == 1 && d->words[0] == BrotliGetDictionary() &&
      d->transforms[0] == BrotliGetTransforms() && d->words[0]->data);
}

/* Writes transformed built-in dictionary word. Returns its length, or 0 if
   request should be processed (or rejected) by the generic code. Writes at most
   16 bytes past the end of the result, see FastCopyMatch.
   |address| is zero-based, |len| is the length of the original word. */
static BROTLI_NOINLINE size_t FastDictionaryWord(
    const BrotliDecoderState* s, uint8_t* dst, size_t address, size_t len) {
  const BrotliDictionary* words = s->dictionary->words[0];
  const BrotliTransforms* transforms = s->dictionary->transforms[0];
  uint8_t* out = dst;
  const uint8_t* triplet;
  const uint8_t* prefix;
  const uint8_t* suffix;
  const uint8_t* word;
  size_t type;
  size_t shift;
  size_t transform_idx;
  size_t offset;
  if (!s->use_builtin_dictionary ||
      len < BROTLI_MIN_DICTIONARY_WORD_LENGTH ||
      len > BROTLI_MAX_DICTIONARY_WORD_LENGTH) {
    return 0;
  }
  shift = words->size_bits_by_length[len];
  transform_idx = address >> shift;
  offset = words->offsets_by_length[len] + (address & BitMask(shift)) * len;
  /* Up to 9 bytes are skipped by transform and up to 24 bytes are loaded. */
  if (transform_idx >= transforms->num_transforms ||
      offset + 33 > words->data_size) {
    return 0;
  }
  word = words->data + offset;
  triplet = transforms->transforms + 3 * transform_idx;
  type = triplet[1];
  prefix = transforms->prefix_suffix +
      transforms->prefix_suffix_map[triplet[0]];
  suffix = transforms->prefix_suffix +
      transforms->prefix_suffix_map[triplet[2]];
  if (type != BROTLI_TRANSFORM_IDENTITY) {
    size_t cut;
    if (type <= BROTLI_TRANSFORM_OMIT_LAST_9) {
      cut = type;
    } else if (type >= BROTLI_TRANSFORM_OMIT_FIRST_1 &&
               type <= BROTLI_TRANSFORM_OMIT_FIRST_9) {
      cut = type - (BROTLI_TRANSFORM_OMIT_FIRST_1 - 1);
      word += cut;
    } else if (type == BROTLI_TRANSFORM_UPPERCASE_FIRST && word[0] < 0xC0) {
      cut = 0;
    } else {
      return (size_t)BrotliTransformDictionaryWord(
          dst, word, (int)len, transforms, (int)transform_idx);
    }
    if (cut >= len) return 0;
    len -= cut;
  }
  BrotliUnalignedWrite64(out, BrotliUnalignedRead64(prefix + 1));
  out += prefix[0];
  FastCopy16(out, word);
  if (len > 16) {
    BrotliUnalignedWrite64(out + 16, BrotliUnalignedRead64(word + 16));
  }
  if (type == BROTLI_TRANSFORM_UPPERCASE_FIRST) {
    if (out[0] >= 'a' && out[0] <= 'z') out[0] ^= 32;
  }
  out += len;
  BrotliUnalignedWrite64(out, BrotliUnalignedRead64(suffix + 1));
  out += suffix[0];
  return (size_t)(out - dst);
}

static BROTLI_NOINLINE FastLoopExit ProcessCommandsFast(
    BrotliDecoderState* s, int* insert_length) {
  /* Bit reader. */
  brotli_reg_t val = s->br.val_;
  brotli_reg_t bit_pos = s->br.bit_pos_;
  const uint8_t* next_in = s->br.next_in;
  const uint8_t* const guard_in = s->br.guard_in;
  /* Output. */
  uint8_t* const ringbuffer = s->ringbuffer;
  const size_t ringbuffer_size = (size_t)s->ringbuffer_size;
  const size_t ringbuffer_mask = (size_t)s->ringbuffer_mask;
  size_t pos = (size_t)s->pos;
  int64_t remaining = s->meta_block_remaining_len;
  /* Block-switch bound state; all block switches happen outside. */
  const HuffmanCode* const htree_command = s->htree_command;
  const HuffmanCode* const literal_htree = s->literal_htree;
  const HuffmanCode* const* const context_htrees = (const HuffmanCode* const*)s->context_htrees;
  HuffmanCode** const distance_htrees = s->distance_hgroup.htrees;
  const uint8_t* const dist_context_map_slice = s->dist_context_map_slice;
  const uint8_t* const context_lookup = s->context_lookup;
  const int trivial_literal_context = s->trivial_literal_context;
  brotli_reg_t literals_left = s->block_length[0];
  brotli_reg_t commands_left = s->block_length[1];
  brotli_reg_t distances_left = s->block_length[2];
  /* Distances. */
  const BrotliMetablockBodyArena* const body = &s->arena.body;
  const brotli_reg_t distance_postfix_bits = s->distance_postfix_bits;
  const size_t max_backward_distance = (size_t)s->max_backward_distance;
  size_t max_distance = (size_t)s->max_distance;
  int* const dist_rb = s->dist_rb;
  uint32_t dist_rb_idx = (uint32_t)s->dist_rb_idx;

  FastLoopExit result;
  CmdLutElement cmd;
  size_t insert = 0;
  size_t copy = 0;

  s->use_builtin_dictionary = HasOnlyBuiltInDictionary(s);
  if (bit_pos > 63) {
    /* Accumulator is full, return one byte. */
    bit_pos -= 8;
    --next_in;
  }

  if (BROTLI_PREDICT_TRUE(next_in < guard_in)) FAST_REFILL();

  for (;;) {
    uint32_t entry;
    brotli_reg_t code;
    size_t distance;

    if (BROTLI_PREDICT_FALSE(next_in >= guard_in) ||
        BROTLI_PREDICT_FALSE(commands_left == 0)) {
      result = FAST_LOOP_COMMAND_BEGIN;
      goto save_state;
    }
    /* From here up to the distance (excluding literals) at most 63 bits are
       consumed before the last refill, i.e. less than 24 bytes are accessed. */
    {
      const HuffmanCode* first = htree_command + (val & HUFFMAN_TABLE_MASK);
      FAST_REFILL();
      FAST_READ_SYMBOL_AT(entry, first);
    }
    cmd = kCmdLut[entry >> 16];
    --commands_left;
    insert = cmd.insert_len_offset +
        (size_t)(val & BitMask(cmd.insert_len_extra_bits));
    FAST_DROP((brotli_reg_t)cmd.insert_len_extra_bits);
    if (BROTLI_PREDICT_FALSE(cmd.copy_len_extra_bits > 16)) FAST_REFILL();
    copy = cmd.copy_len_offset +
        (size_t)(val & BitMask(cmd.copy_len_extra_bits));
    FAST_DROP((brotli_reg_t)cmd.copy_len_extra_bits);

    if (insert != 0) {
      uint8_t* out = ringbuffer + pos;
      uint8_t* const out_end = out + insert;
      remaining -= (int64_t)insert;
      if (BROTLI_PREDICT_FALSE(insert > literals_left) ||
          BROTLI_PREDICT_FALSE(insert >= ringbuffer_size - pos)) {
        result = FAST_LOOP_COMMAND_INNER;
        goto save_command;
      }
      /* Literal takes at most 15 bits; test covers the whole run. */
      if (BROTLI_PREDICT_FALSE(
          guard_in - next_in <= (ptrdiff_t)(2 * insert))) {
        result = FAST_LOOP_COMMAND_INNER;
        goto save_command;
      }
      if (trivial_literal_context) {
        /* Refill on every step looks wasteful, but it costs almost no latency
           and leaves just one hard-to-predict branch per run. */
        while (BROTLI_PREDICT_FALSE(out_end - out > 8)) {
          FAST_REFILL();
          FAST_READ_SYMBOL(entry, literal_htree);
          out[0] = (uint8_t)(entry >> 16);
          FAST_READ_SYMBOL(entry, literal_htree);
          out[1] = (uint8_t)(entry >> 16);
          FAST_READ_SYMBOL(entry, literal_htree);
          out[2] = (uint8_t)(entry >> 16);
          out += 3;
        }
        if ((bit_pos & 0xFF) < 15) FAST_REFILL();
        do {
          const HuffmanCode* first = literal_htree + (val & HUFFMAN_TABLE_MASK);
          FAST_REFILL();
          FAST_READ_SYMBOL_AT(entry, first);
          *out++ = (uint8_t)(entry >> 16);
        } while (out != out_end);
      } else {
        size_t p1 = ringbuffer[(pos - 1) & ringbuffer_mask];
        size_t c2 = context_lookup[
            256 + ringbuffer[(pos - 2) & ringbuffer_mask]];
        if ((bit_pos & 0xFF) < 15) FAST_REFILL();
        do {
          const HuffmanCode* htree =
              context_htrees[context_lookup[p1] | c2] + (val & HUFFMAN_TABLE_MASK);
          FAST_REFILL();
          c2 = context_lookup[256 + p1];
          FAST_READ_SYMBOL_AT(entry, htree);
          p1 = (entry >> 16) & 0xFF;
          *out++ = (uint8_t)p1;
        } while (out != out_end);
      }
      literals_left -= insert;
      pos += insert;
      if (BROTLI_PREDICT_FALSE(remaining <= 0)) {
        insert = 0;
        result = FAST_LOOP_METABLOCK_DONE;
        goto save_command;
      }
    }

    if (cmd.distance_code >= 0) {
      code = 0;
    } else {
      if (BROTLI_PREDICT_FALSE(distances_left == 0) ||
          BROTLI_PREDICT_FALSE(next_in >= guard_in)) {
        result = FAST_LOOP_POST_DECODE_LITERALS;
        goto save_command;
      }
      --distances_left;
      if ((bit_pos & 0xFF) < 47) FAST_REFILL();
      FAST_READ_SYMBOL(entry,
          distance_htrees[dist_context_map_slice[cmd.context]]);
      code = entry >> 16;
    }
    if (code >= BROTLI_NUM_DISTANCE_SHORT_CODES) {
      const brotli_reg_t nbits = body->dist_extra_bits[code];
      distance = (size_t)(int)(body->dist_offset[code] +
          ((val & BitMask(nbits)) << distance_postfix_bits));
      FAST_DROP(nbits);
    } else if (code == 0) {
      distance = (size_t)dist_rb[(dist_rb_idx - 1) & 3];
    } else if (code < 4) {
      distance = (size_t)dist_rb[(dist_rb_idx - 1 - code) & 3];
    } else {
      /* 4..9 adjust last distance, 10..15 - the second last. */
      const uint32_t is_second = (code >= 10);
      const uint32_t base = (uint32_t)code - (is_second ? 10 : 4);
      const int delta = (int)((0x605142u >> (4 * base)) & 0xF) - 3;
      const int d = dist_rb[(dist_rb_idx - 1 - is_second) & 3] + delta;
      distance = (size_t)((d <= 0) ? 0x7FFFFFFF : d);
    }
    if (max_distance != max_backward_distance) {
      max_distance = BROTLI_MIN(size_t, pos, max_backward_distance);
    }

    {
      const size_t src_start = (pos - distance) & ringbuffer_mask;
      if (BROTLI_PREDICT_FALSE(distance > max_distance)) {
        const size_t len = FastDictionaryWord(s, ringbuffer + pos,
            distance - max_distance - 1, copy);
        if (len != 0 && len < ringbuffer_size - pos) {
          /* Dictionary references do not update last distances. */
          pos += len;
          remaining -= (int64_t)len;
          if (BROTLI_PREDICT_FALSE(remaining <= 0)) {
            result = FAST_LOOP_METABLOCK_DONE;
            goto save_state;
          }
          continue;
        }
      }
      if (BROTLI_PREDICT_FALSE(distance > max_distance) ||
          BROTLI_PREDICT_FALSE(pos + copy >= ringbuffer_size) ||
          BROTLI_PREDICT_FALSE(src_start + copy >= ringbuffer_size)) {
        s->distance_code = (int)distance;
        s->distance_context = (code == 0) ? 1 : 0;
        dist_rb_idx -= (code == 0) ? 1 : 0;
        result = FAST_LOOP_POST_DECODE_DISTANCE;
        s->copy_length = (int)copy;
        goto save_state;
      }
      if (code != 0) {
        dist_rb[dist_rb_idx & 3] = (int)distance;
        ++dist_rb_idx;
      }
      FastCopyMatch(ringbuffer + pos, ringbuffer + src_start, distance, copy);
      pos += copy;
      remaining -= (int64_t)copy;
      if (BROTLI_PREDICT_FALSE(remaining <= 0)) {
        result = FAST_LOOP_METABLOCK_DONE;
        goto save_state;
      }
    }
  }

save_command:
  s->distance_code = cmd.distance_code;
  s->distance_context = cmd.context;
  s->dist_htree_index = dist_context_map_slice[cmd.context];
  s->copy_length = (int)copy;

save_state:
  s->br.val_ = val;
  s->br.bit_pos_ = bit_pos & 0xFF;
  s->br.next_in = next_in;
  s->pos = (int)pos;
  s->meta_block_remaining_len = (int)remaining;
  s->block_length[0] = literals_left;
  s->block_length[1] = commands_left;
  s->block_length[2] = distances_left;
  s->max_distance = (int)max_distance;
  s->dist_rb_idx = (int)dist_rb_idx;
  *insert_length = (int)insert;
  return result;
}

#undef FAST_READ_SYMBOL
#undef FAST_DROP
#undef FAST_REFILL
