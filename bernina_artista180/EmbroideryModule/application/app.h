/* The Bernina Artista 180 embroidery-module application, rebuilt in C --
 * what every part of it shares.
 *
 * Companion to ../bootrom. Where the boot ROM owns H'000000-H'002FFF and the
 * CPU's real vector table, this covers the application the boot ROM hands
 * over to: the table at H'200000 the boot ROM's trampolines fetch handlers
 * from, the identity block, and the code above it.
 *
 * Scale, measured rather than guessed (tool/analyze_dump.dart --apptable
 * 200000): the code region runs H'200000-H'22FFFF, ~1078 routines the static
 * pass can see. Entry table slots in use: 0 (entry), 36 and 40 (ITU timers),
 * 52/53/54 (SCI0 ERI/RXI/TXI). There is no 'G' alt-entry (slot 1 is zero),
 * unlike the sewing machine.
 *
 * There are no stubs left. Every routine this application defines has a real
 * body, and every slot of the entry table at H'200000 -- the entry point,
 * the two ITU stepper interrupts and the three SCI0 interrupts -- points at
 * one. What is not reconstructed -- the boot ROM's prologue thunks and the
 * flash driver copied to RAM -- is reached at its original address through
 * the app_native.h nat_* calls, so the original runs rather than something
 * pretending to.
 */
#ifndef APP_H
#define APP_H

#include "../bootrom/h8_3003.h"

/* ---- startup (app_boot.c) ----------------------------------------------
 * The entry sequence the boot ROM jumps to at H'2004B8. memory_check always
 * says cold (H'201104: load 1, return); cold_start clears the work RAM and
 * copies the initialised data; app_init is the real main and never returns;
 * app_main is the trap it falls into if it ever does (H'201108: BRA self).
 */
u8   memory_check(void);   /* H'201104 */
void cold_start(void);     /* H'2004D8 */
void app_init(void);       /* H'20110A */
void app_main(void);       /* H'201108 */

/* ---- bring-up chain (app_bringup.c) ------------------------------------
 * The six routines app_init works through, in order, before it enters the
 * main dispatcher. Each is named for what it does and carries its address.
 * They live in their own file so app_init's calls survive as calls -- an
 * empty routine beside app_init would be inlined away.
 *
 *   H'201C16  the whole of the chip's bring-up: SYSCR, the interrupt
 *             priorities and IRQ sense, the external bus, every I/O port,
 *             ITU channels 1/3/4, DMAC channels 1/2 and SCI0 -- then the
 *             work RAM is cleared and seeded, interrupts are enabled and
 *             three routines are called. RECONSTRUCTED.
 *   H'201998  the first start-up phase: sets the phase byte at H'020889 and
 *             waits for H'020886 and H'02089E to be clear, servicing the
 *             tick and H'20022A each turn. RECONSTRUCTED.
 *   H'2115C6  compares the stored ten-byte identity at H'028E7C against the
 *             image's at H'200100 and rewrites it if it has changed.
 *             RECONSTRUCTED.
 *   H'201B10  lays down eighteen work pointers at H'024000. RECONSTRUCTED.
 *   H'20B5BA  the settings/card bring-up: walks the card directory at
 *             H'280000, then scans the design area for its two four-byte
 *             markers, filling the per-block size table and bitmap.
 *             RECONSTRUCTED, in app_settings.c -- at 852 instructions in
 *             257 basic blocks it is much the largest of the six and has a
 *             file to itself.
 *   H'210E64  marks the current item live and lays down the three H'022E
 *             stitch arrays and the frame buffer. RECONSTRUCTED.
 *
 * Checked against the original with tool/compare_routines.dart, specs
 * bringup_routines.json and settings_routines.json. Two paths are in
 * neither, because the harness cannot decide them -- they wait on bytes only
 * an interrupt clears, and the original does not return under it either; see
 * bringup_routines.json's comment.
 *
 * The dispatcher app_init falls into, H'20112A, is reconstructed on its own
 * in app_dispatch.c -- it is the machine's main loop and never returns.
 */
void interrupt_controller_init(void);  /* H'201C16 */
void startup_phase_init(void);         /* H'201998 */
void slot_table_init(void);            /* H'2115C6 */
void work_pointer_table_init(void);    /* H'201B10 */
void settings_bringup(void);           /* H'20B5BA */
void card_pass_gate(u8 kind);          /* H'20B56C */
u8   design_load(u8 slot);             /* H'20C7DA */
void design_prepare(u8 how, u32 end_in); /* H'209EEE; end_in is ER1 at entry,
                                         the end offset the edit's shift starts
                                         from when the scan sees no H'81 */
/* ER1 at every call of H'209EEE from the main loop and its request arms:
 * main never writes ER1, its callees save what they use, and the boot's
 * memory init (H'2004D8) leaves it at H'002303BE -- its last load, for a
 * copy whose bounds are equal and which returns without touching it --
 * before the JSR to main at H'2004D0. */
#define PREPARE_END_MAIN 0x002303BEUL

/* ---- session and slot leaves (app_session.c) --------------------------- */
u8   colour_table_sync(void);          /* H'21BF82 */
void colour_sequence_apply(void);      /* H'21BE3A */
void slot_ident_step(void);            /* H'211814 */
void slot_offset_step(void);           /* H'2117A2 */
void request_de_dispatch(void);        /* H'20DBBA */
void request_dd_dispatch(void);        /* H'20F250 */

/* ---- the card sequencers (app_card.c) ---------------------------------- */
void card_store_step(void);            /* H'20DC74 */
void card_load_one(void);              /* H'20DDF4 */
void card_load_range(void);            /* H'20DF10 */
void card_load_capped(void);           /* H'20E122 */
void card_measure(void);               /* H'20E30E */
void card_format(void);                /* H'20E87C */
void card_finish(void);                /* H'20EDC2 */
void card_merge(void);                 /* H'20E97E */

/* ---- the panel arms (app_panel.c) -------------------------------------- */
void panel_card_status(void);          /* H'20FF48 */
void panel_refresh(void);              /* H'2101B8 */
void panel_progress(void);             /* H'21006C */
void panel_ready_status(void);         /* H'20FD70 */
void panel_enter_edit(void);           /* H'20FA4C */
void panel_restore_kind(void);         /* H'20FCAA */
void card_slot_scan(void);             /* H'20D6DE */
u8   card_thumbnails(void);            /* H'20CD84 */
u8   panel_state_update(void);         /* H'21042C */
u8   design_scan_flags(void);          /* H'20809C */

/* ---- the leaves the panel arms call (app_leaves.c) --------------------- */
u16  card_present_get(void);           /* H'2193D4 */
u16  region_ready_get(void);           /* H'2193DC */
void work_block_save(void);            /* H'20F9FC */
void work_block_restore(void);         /* H'20FA08 */
u16  card_region_open(void);           /* H'21930A */
u16  session_close(u16 arg);           /* H'21966A */
void session_reopen(void);             /* H'219230 */
u8   session_flags_set(void);          /* H'210776 */
u16  design_fits(void);                /* H'2193E4 */
u16  design_fill_percent(void);        /* H'219432 */
u16  design_prepare_sew(void);         /* H'2194AC */
u16  colour_block_select(u16 which);   /* H'21993E */
void card_slot_erase(u8 slot);         /* H'20D77C */
u8   card_used_percent(void);          /* H'20D94A */
void design_tail_shift(u8 mode);       /* H'20F8A6 */
u8   card_design_store(void);          /* H'20C094 */

/* ---- the session and geometry block (app_geometry.c) ------------------- */
void tick_reset(void);                 /* H'216CEA */
void region_slots_swap(void);          /* H'21CCAE */
u32  design_length(u32 at);            /* H'2185BC */
u32  hoop_capacity(void);              /* H'217274 */
u32  hoop_usable(void);                /* H'217298 */
u32  design_bitmap_bytes(u32 er4);     /* H'2186AC */
void work_block_copy(u8 mode);         /* H'202426 */
void flash_load_and_run(u32 page, u32 src);   /* H'21CC1C */
u16  card_line_probe(void);            /* H'216A74 */
u16  card_flash_id(void);              /* H'21798E */
u32  region_begin(void);               /* H'217B52 */
u16  region_scan_reset(void);          /* H'217C2E */
u16  slot_header_write(void);          /* H'217D28 */
u16  slot_write(u16 slot);             /* H'217D54 */
u16  slot_read(u16 slot);              /* H'217E78 */
u16  card_header_read(void);           /* H'217D9C */
u16  page_read(u16 which);             /* H'217ED0 */
u16  page_verify(u16 which);           /* H'2180A8 */
u16  slots_shift_down(u16 slot);       /* H'217F76 */
u16  descriptor_seed(void);            /* H'21873E */
u16  descriptor_flush(void);           /* H'218284 */
u16  descriptor_bounds(void);          /* H'218B00 */
void descriptor_size(u16 n);           /* H'218BB4 */
void descriptor_page_set(u32 v, u16 which);   /* H'2187A0 */
u16  descriptor_tail(u16 which);       /* H'218B24 */
void descriptor_reset(void);           /* H'218E6E */
void descriptor_thumbnail(u16 slot);   /* H'218BFE */
void palette_apply(void);              /* H'218398 */
void palette_reset(void);              /* H'2183F4 */
u16  palette_changed(void);            /* H'21856C */
u16  session_prepare(void);            /* H'2191F4 */
u16  card_directory_load(u16 keep);    /* H'218F10 */
void card_thumbnails_page(void);       /* H'20CA2A */

/* ---- the block movers and stream readers (app_stream.c) --------------- */
u16  pointer_ok(u32 at);               /* H'2169F6 */
void dma_move(u32 src, u32 dst, u16 len);      /* H'216ADC */
void dma_move_copy(u32 src, u32 dst, u16 len); /* H'21C9DC */
void page_stage_read(u32 at);          /* H'216B22 */
void block_write(u32 src, u32 dst, u16 len);   /* H'216C0C */
u16  hoop_slot_alloc(void);            /* H'216D00 */
u8   stream_get(void);                 /* H'217590 */
u16  hoop_chain_free(u32 head);        /* H'217630 */
u16  stream_seek(u32 n);               /* H'217AA8 */
u16  region_clear(void);               /* H'217C62 */
u32  stream_put_block(u32 src, u32 len);       /* H'217CE8 */
u16  stream_put_stacked(u32 len, u32 src);     /* H'2185E4 */
u16  stream_put_design(u32 src);       /* H'218602 */
u16  stream_put_10E(void);             /* H'218764 */
u16  stream_put_descriptor(u32 er4);   /* H'21862A */
u16  stream_sync_mode(u16 want);       /* H'218080 */
u16  stream_read_block(u32 dst, u32 len, u32 seek);  /* H'218246 */
u16  card_defaults(void);              /* H'219130 */
void region_checksum(u32 at);          /* H'200380 */

/* ---- the leaves below the movers (app_flash.c) ------------------------ */
u32  string_copy(u32 dst, u32 src);    /* H'22F1CE */
u32  mix_er2(u32 word, u32 er2, u32 er3);   /* H'200300 */
u32  mix_er3(u32 word, u32 er2, u32 er3);   /* H'200340 */
void flash_chip_erase(void);           /* H'216A08 */
void flash_write_arm(u32 at);          /* H'216B54 */
u16  flash_write_wait(u32 at);         /* H'216B8C */
void flash_page_program(u32 at);       /* H'216BD8 */
u16  stream_put(u8 byte);              /* H'217B92 */
u16  stream_read_record(void);         /* H'217FB6 */

/* ---- the card sequencers' leaves (app_cardleaf.c) --------------------- */
void flash_load_alt(u32 page, u32 src);     /* H'21CBD8 */
u8   card_block_scan(u32 table, u32 at);    /* H'20E4BA */
u8   design_save_copy(void);                /* H'20E586 */
u8   design_restore_copy(void);             /* H'20E616 */
u8   card_page_load(void);                  /* H'20E762 */
u8   design_mark_end(u32 at, u8 mark);      /* H'20E7F4 */
u8   card_write_design(void);               /* H'20E6A2 */
u8   design_append_saved(void);             /* H'20E22A */
u8   block_extent(u32 out, u8 index);       /* H'20EF18 */
u8   move_split(u32 rec);                   /* H'20F044 */
void screen_frame_update(void);             /* H'22D228 */

/* ---- the move planner (app_move.c) -------------------------------------
 * What screen_frame_update hands a new carriage target to. Everything here
 * is IEEE single precision in a longword, worked through app_float.c.
 */
u32  fp_round_to_int(u32 v);                /* H'22DE26 */
void screen_rotate_pair(u32 pa, u32 pb);    /* H'2296C4 */
void move_run_steps(u32 x_target, u32 y_target); /* H'22A4E0 */
void move_to_target(u32 x, u32 y);          /* H'22A29A */
void step_plot(u16 count);                   /* H'22952A */
void curve_fit(u16 ix, u32 run_end_ptr, u32 spare_ptr, u32 w14_ptr,
               u32 flag_ptr, u16 mode);      /* H'22180A */
void narrow_fit(u32 w10_ptr, u16 w1E, u32 f0C, u32 f08, u32 w04_ptr,
                u32 w12_ptr, u32 count_ptr); /* H'22C32C */
void group_commit(u32 w06_ptr, u32 count_ptr, u32 w04_ptr, u32 end_ptr,
                  u32 flag_at);              /* H'21E7EA */
void join_offsets(u16 runlen, u16 pass1, u16 block1, u32 pass2, u32 block2,
                  u32 ed08_ptr, u32 ed0c_ptr, u32 flag_ptr); /* H'2278B4 */
void rail_emit(u16 n, u16 pass, u16 block, u32 acc_ptr,
               u32 flag_ptr);                                /* H'227FA2 */
void pass_mode(u16 r3, u16 w30, u32 fp32);                   /* H'2237BC */

/* ---- the stitch placer (app_place.c) --------------------------------- */
void stitch_place(u16 n);                   /* H'22AC02 */

/* ---- the outline step (app_outline.c) -------------------------------- */
void outline_step(u32 out);                 /* H'2225FE */
void satin_step(u32 out);                   /* H'225F4A */
void curve_check(u32 out);                  /* H'2269AA */
void move_scale_table_init(void);           /* H'22A706 */

/* ---- the frame (app_frame.c) -------------------------------------------
 * The four routines screen_frame_update calls directly, in the order it
 * calls them. They share one working set in H'04E6xx-H'05EExx.
 */
void frame_state_reset(void);               /* H'220028 */
u8   frame_transform_load(void);            /* H'21DC4E */
void frame_path_plan(void);                 /* H'228E20 */
void frame_command_run(void);               /* H'22DE5C */

/* ---- the step cursor (app_step.c) --------------------------------------
 * The path the two halves of the frame share: H'044E08 and H'047CF4 hold
 * one coordinate each per step, H'04ABE3 five command bytes, and H'04E69A
 * says how many steps there are.
 */
void step_cursor_read(u32 cursor_at, u32 out1, u32 out2);  /* H'22A9A2 */
void step_cursor_rewind(u32 cursor_at);     /* H'22AA50 */
void design_step_read(u32 out1, u32 out2);  /* H'227394 */

/* ---- the hub (app_hub.c) -----------------------------------------------
 * H'22D3F8, the one routine frame_command_run calls per pass, and where
 * the frame's work actually happens.
 */
void frame_hub(u32 blk);                    /* H'22D3F8 */

/* ---- the path smoother (app_smooth.c) ----------------------------------
 * H'224398, the first thing the hub does in every colour block.
 */
void path_smooth(u32 start, u32 blk);       /* H'224398 */

/* ---- the smoothed-corner stitch emitter (app_curve.c) ------------------
 * H'229790, which path_smooth calls to lay a cut corner down as a satin
 * rail over the four control points at H'04E78C..H'04E7A8.
 */
void curve_emit(void);                      /* H'229790 */

/* ---- the design's transformed extent (app_extent.c) --------------------
 * H'20398C lays the rotated design box out on the hoop and starts the sew;
 * these are the edge-finding helpers it leans on.
 */
u32  outer_max(u32 v0, u32 v1, u32 v2, u32 v3);  /* H'207B3E */
u32  outer_min(u32 v0, u32 v1, u32 v2, u32 v3);  /* H'207BAC */
void pair_min_mag(u32 a_ptr, u32 b_ptr);         /* H'205388 */
u8   settings_poll(void);                       /* H'2096B0 */

/* ---- the link-session command processor (app_link.c) -------------------
 * H'20A934's finalise trio: clear the card-work RAM to a clean slate.
 */
void record_reset(void);                       /* H'2020C4 */
void card_bufs_clear(void);                    /* H'202152 */
void card_header_init(void);                   /* H'2021E4 */

/* The session-slot layer H'20A934's slot helpers stand on. */
u16  region_defaults(void);                    /* H'2191F4 */
u16  slot_load_valid(u16 idx);                 /* H'217E78 */
u16  stream_load(u16 mode);                    /* H'218968 */
u16  slot_header_load(u16 idx);                /* H'218D12 */
u16  slot_pointers_check(u16 mode);            /* H'2180A8 */
u16  design_count(void);                       /* H'21921A */
u16  slot_load_header(u16 arg, u16 mode);      /* H'219844 */
u16  slot_load_stream(u16 arg, u16 mode);      /* H'2198D0 */
u16  slot_run_ok(void);                        /* H'219712 */
u16  slot_cmd_open(u16 arg, u16 mode);         /* H'219746 */
u32  design_pull(u32 dst);                     /* H'2181E4 */
u16  design_fetch(void);                       /* H'218944 */
u16  design_crc_ok(void);                      /* H'21845A */
u16  page_crc_ok(void);                        /* H'21849A */
u16  design_blocks_expand(void);               /* H'218846 */
u16  slot_sew_check(u16 arg);                  /* H'219354 */
u32  design_stream_copy(u32 dst, u16 skip);    /* H'2182AA */
void design_put_marker(u8 a, u8 b);            /* H'2187E0 */
u16  design_append(u16 skip);                  /* H'218E20 */
u16  slot_open_sew(u16 arg, u16 skip, u16 mark_a, u16 mark_b); /* H'219540 */
void frame_codes_handover(void);               /* H'227294, app_frame.c */
void move_step_count(u32 dx_f, u32 dy_f, u32 divided, u32 count); /* H'228CEC, app_move.c */
void design_blocks_measure(void);              /* H'21C05E, app_session.c */
u8   design_blocks_fit(void);                  /* H'21C3DC, app_session.c */
void design_copy_prepare(void);                /* H'21C80A, app_session.c */
u8   card_page_locate(u8 slot, u8 mode);       /* H'20C62C, app_cardleaf.c */
u16  frame_source_select(void);                /* H'21CD9A, app_frame.c */
void frame_scale_setup(void);                  /* H'21D58C, app_frame.c */
u16  step_next(u32 dx, u32 dy, u32 rec);       /* H'21CF70, app_step.c */
u16  sew_time_estimate(u16 prev);              /* H'212F68, app_measure.c */
void link_position_request(void);              /* H'207C1A, app_sew.c */
void stitch_direction_classify(void);          /* H'212C74, app_motor.c */
void stitch_plan(void);                        /* H'2131DA, app_motor.c */
void block_table_order(u8 slots);              /* H'20D2D6, app_settings.c */
void design_extent(u8 mirror, u8 rot);         /* H'21B72A, app_transform.c */

/* ---- the segment fitter's subtree, app_fitter.c ------------------------ */
void ring_step(u16 kind);                                   /* H'22D064 */
void side_point(u32 dist, u32 ax, u32 ay, u32 bx, u32 by, u32 px, u32 py,
                u32 ox_at, u32 oy_at);                      /* H'22EC58 */
void line_intersect(u32 x1, u32 y1, u32 ang1, u32 x2, u32 y2, u32 ang2,
                    u32 ox_at, u32 oy_at);                  /* H'228794 */
void foot_point(u32 px, u32 py, u32 ax, u32 ay, u32 bx, u32 by,
                u32 ox_at, u32 oy_at);                      /* H'2286AE */
void rail_walk(u32 px_at, u32 py_at, u32 ax_at, u32 ay_at, u32 bx_at,
               u32 by_at, u32 offset);                      /* H'21FC9E */
void emit_point(u32 x, u32 y, u16 slot);                    /* H'22EF06 */
void link_pair(u32 x1_at, u32 y1_at, u32 x2_at, u32 y2_at, u32 scale,
               u16 w1, u16 w2);                             /* H'21E59A */
void outline_emit(u16 kind, u32 x1_at, u32 y1_at, u32 x2_at, u32 y2_at);   /* H'21F3E8 */
void pair_emit(u16 kind, u32 x_at, u32 y_at, u32 ux, u32 uy);              /* H'22BEDC */
void slot_emit(u16 kind, u32 x1_at, u32 y1_at, u32 x2_at, u32 y2_at);      /* H'22A3E6 */
void closing_pair(u32 out1_at, u32 out2_at, u16 i, u16 e1, u32 tab_a, u32 tab_b,
                  u32 p22_at, u32 p1a_at, u32 p0a_at, u32 p12_at);        /* H'22703E */
void spread_pair(u32 k, u32 v4a, u32 v64, u32 v68, u32 tab_a, u32 tab_b, u16 i,
                 u32 p0a_at, u32 p12_at);                                  /* H'22EA74 */
void narrow_tail(u16 w10, u16 uw0c, u16 e1, u16 count, u32 out_at);      /* H'22E4AE */
void gap_scales(u32 p3c_at, u32 p36_at, u32 ang_at, u32 v84_at, u32 vac_at,
                u32 o4e_at, u32 o4a_at, u32 o2a_at, u32 o64_at);           /* H'228248 */
void fit_open(u32 step_at, u32 w1a_at, u32 tab_x, u32 tab_y, u16 i, u32 o5c_at,
              u32 p3c_at, u32 p36_at, u32 flag_at);                        /* H'226C12 */
void ring_settle(u16 mode, u32 p00_at, u32 p2a_at, u32 p22_at, u32 p1a_at,
                 u32 p02_at, u32 tab_x, u32 tab_y);                        /* H'220C3A */
void item_defaults_if_invalid(void);           /* H'2094E4, app_move.c */
u16  sew_output_step(u32 dx, u32 dy, u32 kind); /* H'21D7A0, app_move.c */
void move_output(u16 dx, u16 dy, u16 last);    /* H'228A9C, app_move.c */
u8   step_command_decode(u32 pair, u32 base, u32 dx, u32 dy, u32 kind); /* H'21D214 */
u16  stream_seek_ptr(void);                    /* H'2181C2 */
u16  slot_load_seek(u16 arg, u16 mode);        /* H'219888 */
u8   stream_pop(void);                         /* H'2181DE */
u8   stream_pop_arm(void);                      /* H'2198CA */
u16  region_defaults_arm(void);                /* H'219994 */
u16  slot_cmd_remove(u16 arg);                 /* H'21993E */
u16  card_design_extract(u8 slot);             /* H'20D006 */
void link_command(void);                       /* H'20A934 */
void sew_command(void);                        /* H'20545A */
u8   rotation_oblique(void);                   /* H'208B28 */
u8   record_changed(void);                     /* H'209AB6 */
void replace_design(void);                     /* H'206ADE */
void hoop_nudge(void);                          /* H'203380 */
void hoop_place(void);                          /* H'20398C */
u8   fits_x(u32 mode);                          /* H'208BDE */
u8   fits_y(u32 mode);                          /* H'208F9A */
u8   travel_room(u32 mode, u32 which);          /* H'2082DE */
u8   extent_fits(void);                          /* H'208388 */

/* ---- the block reset and the distance (app_geom.c) ---------------------
 * The two the smoother and the hub share: H'223B32 is what clears
 * H'04E6A4 at the top of every block, and H'220A14 is where every length
 * the smoother compares comes from.
 */
void block_reset(void);                     /* H'223B32 */
void step_length(u32 x0, u32 y0, u32 x1, u32 y1, u32 out);  /* H'220A14 */
u32  fp_tan(u32 x);                         /* H'22F48C */
void offset_from_line(u32 x0, u32 y0, u32 x1, u32 y1, u32 heading,
                      u32 out);             /* H'220A8A */
void offset_from_step(u32 x0, u32 y0, u32 x1, u32 y1, u32 x2, u32 y2,
                      u32 out);             /* H'220B20 */

/* ---- the hub's fourth arm (app_arm.c) ----------------------------------
 * H'220BB0 picks between the sweep and H'21EE46 on H'04E69E. H'22180A and
 * H'22C32C, the two routines the sweep drives, are curve_fit (app_fit.c)
 * and narrow_fit (app_curl.c), over the fitter's subtree in app_fitter.c.
 */
void plan_sweep(u16 start, u32 count_at, u32 spare_at, u32 flag_at);
                                            /* H'22B854 */
void plan_step(u16 mode, u16 count, u32 step_at, u32 pass_at, u32 block_at,
               u32 a_at, u32 b_at, u32 flag_at);      /* H'2277C8 */
void plan_list(u16 start, u32 count_at, u32 flag_at);
                                            /* H'21F682 */
void plan_blocks(u32 start_at, u32 count_at, u32 flag_at);
                                            /* H'21EE46 */
void plan_arm(u32 count_at, u32 flag_at);    /* H'220BB0 */
void step_classify(u32 out);                 /* H'223DD4 */
void step_place(u32 out);                    /* H'2259D6 */
void plan_index(u16 n, u32 pass_at, u32 block_at);  /* H'2281F6 */
u32  fp_sqrt(u32 v);                        /* H'22F268 */
u32  fp_sin(u32 x);                         /* H'22F258 */
u32  fp_cos(u32 x);                         /* H'22F8E0 */
void d_split(u32 hi, u32 lo, u32 expo_at, u32 mant_at);  /* H'22F82C */
void cursor_advance(u16 n, u32 pass_at, u32 block_at, u32 flag_at);  /* H'2276EE */

/* ---- the direction of a step (app_angle.c) ---------------------------- */
u32  fp_atan_signed(u32 v);                 /* H'22F1FC */
u32  fp_atan(u32 v);                        /* H'22F8F4 */
void step_angle(u32 x1, u32 y1, u32 x2, u32 y2, u32 out);  /* H'21E404 */
void home_sequence(void);              /* H'210F08 */
void item_state_init(void);            /* H'210E64 */

/* ---- the main loop (app_dispatch.c) ------------------------------------
 * H'20112A. What app_init falls into and never leaves: one pass of the
 * machine per turn round an infinite loop, a mode word and a row of request
 * flags each selecting one handler through two computed jumps. It reaches
 * the routines it drives at their original addresses -- see app_dispatch.c.
 */
void main_dispatch(void);
void main_dispatch_pass(void);         /* one pass of H'20112A */              /* H'20112A */

/* ---- main-loop handlers (app_handlers.c) -------------------------------
 * The routines main_dispatch delegates the work of a pass to. Most are
 * step-at-a-time state machines on a phase byte, gated on the axes being
 * idle; see app_handlers.c for what each step does.
 */
void link_teardown(void);          /* H'2018F2 */
void item_defaults_reset(void);    /* H'2023D2 */
void phase5_enter(void);           /* H'20192E */
void session_end_sequence(void);   /* H'2017F6 */
void move_to_origin(void);         /* H'20251A */
void park_and_restore(void);       /* H'202612 */
void ready_sequence(void);         /* H'202790 */

/* ---- the stitch stepper (app_stitch.c) ---------------------------------
 * H'202D7A. Walks the design data at H'028F48 and accumulates the frame
 * position; the largest of the handlers, so it has a file to itself.
 */
void stitch_step(void);            /* H'202D7A */

/* ---- the SCI0 interrupt handlers (app_sci.c) ---------------------------
 * The module's end of the serial link. Each handler is a thin
 * interrupt_handler wrapper round an ordinary function, so the body can be
 * compared against the original -- the harness cannot call something that
 * returns by RTE. See ../embroidery_module_serial.md.
 */
void isr_eri0_body(void);          /* H'215328 */
void isr_rxi0_body(void);          /* H'21543C */
void isr_txi0_body(void);          /* H'213C1A */

/* ---- the ITU stepper handlers (app_motor.c) ----------------------------
 * H'211894 and H'2119B4 -- the two motor phase interrupts, the things that
 * actually move the hoop. Same wrapper-plus-body shape as the SCI ones.
 */
void isr_itu3_body(void);          /* H'211894, port A, X */
void isr_itu4_body(void);          /* H'2119B4, port B, Y */

/* The motion engine under them: the phase generation, the acceleration
 * profile, the home switches and the hoop identification. */
void motor_profile_x(void);        /* H'212960 */
void motor_profile_y(void);        /* H'212ACE */
void motor_next_x(void);           /* H'2128AC */
void motor_next_y(void);           /* H'212906 */
void motor_down_x(void);           /* H'212C3C */
void motor_down_y(void);           /* H'212C58 */
void motor_home_x(void);           /* H'213A36 */
void motor_count_x(void);          /* H'213A54 */
void motor_home_y(void);           /* H'213A74 */
void motor_hoop_id(void);          /* H'213AB6 */
void motion_reset(void);           /* H'21187C */
void motion_plan(void);            /* H'211AD4 */
void motion_start(void);           /* H'212836 */

/* ---- screen and session (app_screen.c) ---------------------------------
 * The first of the H'209xxx-H'20Fxxx cluster main_dispatch delegates its
 * display and session work to. The cluster is large -- 156 routines, about
 * 14,000 instructions -- and these are the ones that stand on their own.
 */
void item_settings_load(void);     /* H'209542 */
u32  read_be32(u32 at);            /* H'20C038 */
u8   screen_needs_redraw(void);    /* H'209C02 */
void link_close(void);             /* H'20B50C */

/* ---- per-pass leaves (app_ports.c) -------------------------------------
 * Small routines main_dispatch runs every turn that return, so each is
 * checked byte-for-byte by tool/compare_routines.dart (ports_routines.json).
 */
void panel_switch_poll(void);          /* H'210716 */
void link_flags_clear(void);           /* H'210A1C */
void request_c0_dispatch(void);        /* H'2109B0 */
void link_handshake_step(void);        /* H'2109D0 */
u8   status_ready_query(void);         /* H'20F11E */
u8   item_attr3_query(void);           /* H'21BF4E */
void serial0_tx_gate(void);            /* H'21688E */
u8   item_record_valid(void);          /* H'20935A */
void link_session_reset(void);         /* H'2167F2 */
void stream_position_reset(void);      /* H'2018F2 */
void block_index_locate(void);         /* H'20F130 */
void request_c0_action(void);          /* H'201A6A */
void port_ab_all_high(void);           /* H'213B94 */
u16  addr_in_range(u32 v);             /* H'2169F6 */
void tick_counter_inc(void);           /* H'21878C */
void delay_service(u16 units);         /* H'213BA0 */
void tick_counter_reset(void);         /* H'216CEA */
void porta_update_from_dc8(void);      /* H'212C3C */
void portb_update_from_dc9(void);      /* H'212C58 */
u16  abs_word(u16 v);                  /* H'22F8CC */
u8   tick_counter_get(void);           /* H'21921A */
u16  store_word_21CC0(u16 v);          /* H'219224 */
void clear_long_21CBC(void);           /* H'219656 */
void region_bounds_init(void);         /* H'2192D4 */
void p8_bit0_latch(void);              /* H'213A36 */
u32  stream_remaining(void);           /* H'217274 */
u16  pos_reached_target(void);         /* H'218548 */
void p8_bit0_counter(void);            /* H'213A54 */
void link_slots_clear(void);           /* H'216908 */
void bit_delay(void);                  /* H'216972 */
void serial_tick_service(void);        /* H'21689E */
void session_housekeeping(void);       /* H'20823A */
void link_advance(void);               /* H'210A30 */
void link_restart_wait(void);          /* H'21C91A */
void colour_table_load(void);          /* H'21CC60 */
u16  card_ports_init(void);            /* H'2193AE */
void identity_copy(void);              /* H'2116BA */
void design_buffer_clear(void);        /* H'21C9AA */
void terminator_stamp(u8 index);       /* H'21C748 */
u8   terminator_restore(u8 index);     /* H'21C7AC */
void calibrate_x(void);                /* H'210CFA */
void calibrate_y(void);                /* H'210DB0 */
void record_shadow_take(void);         /* H'209DE4, app_screen.c */
void bus_state_check(void);            /* H'21CD00, app_bringup.c */
void identity_write(void);             /* H'211700, app_bringup.c */
void settings_request_run(void);       /* H'20D876, app_settings.c */
u8   item_kind_not3(void);             /* H'20E956 */
u32  word_scan_len(const u16 *p);      /* H'2185BC */
void store_matrix_slot(u16 idx, u32 val); /* H'2187A0 */
char *str_copy(char *dest, const char *src); /* H'22F1CE */
u16  stitch_ready_flag(void);          /* H'219712 */
void p8_bit1_debounce(void);           /* H'213A74 */
u16  span_reached_target(void);        /* H'218500 */
void clear_pos_tables(void);           /* H'21C96C */

/* ---- low-region helpers (app_scramble.c) -------------------------------
 * The leaf routines wedged into the low region below the entry point. Still
 * live as verbatim bytes at their original addresses (prologue.S) because
 * unreconstructed firmware calls them there; these are the reconstruction,
 * checked one routine at a time by tool/compare_routines.dart.
 */
void block_scramble(u32 *block);           /* H'200380 */
u16  crc16(const u8 *buf, u16 count);      /* H'200488 */

/* ---- software floating point (app_float.c) ------------------------------
 * The module's IEEE-754 single-precision runtime (sign:1, exp:8 biased H'96,
 * mantissa:23). First argument in ER6, second in ER5, result in ER6; pure, so
 * checked one routine at a time by tool/compare_routines.dart.
 */
u32  fp_int_mul(u32 a, u32 b);             /* H'20060C */
u32  fp_from_uint(u32 v);                  /* H'200970 */
u32  fp_from_int(u32 v);                   /* H'200964 */
u32  fp_to_int(u32 v);                     /* H'20092C */
u32  fp_multiply(u32 a, u32 b);            /* H'2006D0 */
u32  fp_divide(u32 a, u32 b);              /* H'200794 */
u32  fp_add_sub(u32 a, u32 b);             /* H'20086C */
u32  fp_subtract(u32 a, u32 b);            /* H'200862 */
u32  int_sdiv(u32 a, u32 b);               /* H'20063E */
u32  int_smod(u32 a, u32 b);               /* H'200658 */
u32  int_udiv(u32 a, u32 b);               /* H'20068C */
int  fp_cmp(u32 a, u32 b);                 /* H'2009AE, as -1 / 0 / 1 */
int  fp_le(u32 a, u32 b);                  /* H'2009AE, then BLE */

/* ---- double precision (app_double.c) ------------------------------------
 * The 64-bit runtime H'2072DE's scaling arithmetic stands on. A double is
 * eight bytes in memory, never a register: an operation takes two addresses
 * and returns the address it wrote, which is not always the first one.
 * H'2009AE and H'2010AC, the two comparisons, answer only in the CCR and are
 * not here -- callers reach them at their original addresses.
 */
u32 *d_mul(u32 *a, const u32 *b);          /* H'2009CC */
u32 *d_div(u32 *a, const u32 *b);          /* H'200CF6 */
u32 *d_add(u32 *a, u32 *b);                /* H'200BB0 */
u32 *d_sub(u32 *a, u32 *b);                /* H'200BA8, negates b in memory */
u32 *d_add_copy(u32 *a, const u32 *b);     /* H'200B30 */
u32 *d_sub_copy(u32 *a, const u32 *b);     /* H'200AF6 */
void d_from_float(u32 *dst, u32 f);        /* H'200ECE */
u32  d_to_float(const u32 *src);           /* H'200F26 */
void d_from_long(u32 *dst, s32 v);         /* H'200FD4 */
void d_from_ulong(u32 *dst, u32 v);        /* H'200FE4 */
s32  d_to_long(const u32 *src);            /* H'201036 */

/* ---- design scaling (app_transform.c) -----------------------------------
 * H'2072DE, run from the main loop when H'0203DB holds 1, 2 or 3.
 */
void design_transform(void);               /* H'2072DE */

/* ---- the preview rasterisers (app_preview.c) ---------------------------
 * What design_transform hands its scaled sizes to: they walk the design and
 * draw it as lines into the one-bit bitmap at H'04D2D0.
 */
void preview_draw(u16 out_x, u16 out_y, u16 raw_x, u16 raw_y,
                  u16 rot_w, u16 mirror_w, u16 req_w);      /* H'21999A */
void preview_draw_fit(u16 wpix, u16 hpix, u16 out_x, u16 out_y,
                      u16 raw_x, u16 raw_y, u16 req_w);     /* H'21A948 */
void bitmap_clear(void);                                    /* H'21A918 */
void bitmap_clear_tail(void);                               /* H'21A8E2 */
u8   row_copy(u16 size, u16 colour_w, u16 req_w);           /* H'21B284 */
u8   session_notify(u8 req);                                /* H'21B6BA */
void preview_pack(u8 colour);                               /* H'21B414 */
void preview_downscale(void);                               /* H'21B0FA */

#endif /* APP_H */
