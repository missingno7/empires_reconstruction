#!/usr/bin/env python3
"""Verification tests for tools/portable/datagen.py.

Run with:  python -m unittest tools.portable.test_datagen -v
       or:  python tools/portable/test_datagen.py
"""
import os
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

THIS_FILE = Path(__file__).resolve()
ROOT = THIS_FILE.parents[2]
if str(THIS_FILE.parent) not in sys.path:
    sys.path.insert(0, str(THIS_FILE.parent))

import datagen as dg  # noqa: E402


class DatagenTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        out_root = Path(cls.tmp.name)
        # Every historical symbol is emitted here, and two ported units own
        # storage the way PROMPTS.C and RESCACHE.C did before runs owned it.
        ported = out_root / 'ported'
        ported.mkdir()
        (ported / 'prompts.c').write_text(
            'dos_int  gb80 = 4;\ndos_char energy_meter = 4;\n'
            'dos_int  hud_prompt_kind = 0;\ndos_int  gb85 = 0;\n', 'utf-8')
        (ported / 'rescache.c').write_text('dos_int music_track_handle = -1;\n', 'utf-8')
        cls.ported = ported
        cls.report, cls.aux = cls.full_inventory(out_root)
        cls.out_root = out_root

    @classmethod
    def full_inventory(cls, out_root):
        with mock.patch.object(dg, 'PORTED_GAME_DIR', cls.ported):
            return dg.generate(out_root / 'portable/generated', out_root / 'docs/portable',
                               verbose=False, run_owned=frozenset())

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    # -- (a) DATA image length -------------------------------------------

    def test_data_image_length_is_0x3902(self):
        self.assertEqual(len(self.aux['image']), 0x3902)
        self.assertEqual(dg.DATA_LEN, 0x3902)
        self.assertTrue(self.report['data_len_ok'])

    def test_generation_succeeds_without_the_exe_present(self):
        # assets/AEPROG.EXE is an OPTIONAL cross-check only; the JSON
        # recipe sources (decoded through the historical tools/*.py
        # encoders) are the sole byte source. Verified here by temporarily
        # hiding the real path from cross_check_against_exe and re-running
        # the full pipeline -- it must produce byte-identical output.
        real_exists = dg.Path.exists
        try:
            dg.Path.exists = lambda self: False if self == dg.EXE_PATH else real_exists(self)
            out2 = Path(tempfile.mkdtemp())
            report2, aux2 = self.full_inventory(out2)
        finally:
            dg.Path.exists = real_exists
        self.assertFalse(report2['exe_cross_check']['checked'])
        self.assertTrue(report2['data_len_ok'])
        self.assertEqual(aux2['image'], self.aux['image'])
        self.assertEqual(report2['game_data']['emitted'], self.report['game_data']['emitted'])

    def test_component_map_covers_data_exactly_once(self):
        components = self.aux['components']
        cursor = 0
        for c in sorted(components, key=lambda c: c['ds_offset']):
            self.assertEqual(c['ds_offset'], cursor,
                              f"gap/overlap before component {c['id']}")
            cursor += c['length']
        self.assertEqual(cursor, dg.DATA_LEN)

    # -- (b) emitted initializer bytes match the historical image --------

    def test_emitted_bytes_match_image_for_a_sample_of_symbols(self):
        image = self.aux['image']
        verify_bytes = self.aux['verify_bytes']
        symbols_by_primary = {s['primary']: s for s in self.aux['symbols']}
        self.assertGreater(len(verify_bytes), 50, 'expected many emitted DATA objects')

        # A struct-shaped component's pointer32/offset16 fields are zeroed
        # in `image` by the encoder (unresolved) but hold a real, link-time
        # pointer *value* in `emitted` -- not a byte pattern this test can
        # predict -- so those specific windows, relative to the component
        # base, are masked out on both sides before comparing.
        ref_windows_by_component = {}
        for c in self.aux['components']:
            windows = []
            for ref in c.get('refs', []):
                width = 4 if ref.get('loc', 'pointer32') == 'pointer32' else 2
                windows.append((ref['offset'], ref['offset'] + width))
            if windows:
                ref_windows_by_component[c['id']] = windows

        # Sample: every 7th emitted DATA symbol (deterministic, covers many
        # formats without comparing all ~100 for speed).
        sample = list(verify_bytes.items())[::7]
        self.assertGreater(len(sample), 5)
        checked = 0
        for primary, emitted in sample:
            sym = symbols_by_primary[primary]
            offset, length = sym['offset'], sym['size']
            expected = bytearray(image[offset:offset + length])
            emitted = bytearray(emitted)
            self.assertEqual(len(emitted), len(expected), f'{primary}: length mismatch')
            comp = next((c for c in self.aux['components'] if c['id'] == sym['component_id']), None)
            if comp is not None:
                comp_local_offset = offset - comp['ds_offset']
                for start, end in ref_windows_by_component.get(comp['id'], []):
                    for i in range(max(start, comp_local_offset), min(end, comp_local_offset + length)):
                        expected[i - comp_local_offset] = 0
                        emitted[i - comp_local_offset] = 0
            self.assertEqual(bytes(emitted), bytes(expected),
                              f'{primary} (DS:{offset:04x}): emitted bytes differ from the DATA '
                              'image outside pointer fields')
            checked += 1
        self.assertGreater(checked, 5)

    def test_ascii_string_symbol_matches_image_exactly(self):
        # A plain ascii-nul-v1 string has no pointer fields, so its emitted
        # bytes must equal the historical image byte-for-byte, no masking.
        image = self.aux['image']
        found = False
        for s in self.aux['symbols']:
            if s['component_id'] is None or s['section'] != 'data':
                continue
            comp = next((c for c in self.aux['components'] if c['id'] == s['component_id']), None)
            if comp is None or comp['format'] != 'ascii-nul-v1':
                continue
            emitted = self.aux['verify_bytes'].get(s['primary'])
            if emitted is None:
                continue
            expected = image[s['offset']:s['offset'] + s['size']]
            self.assertEqual(emitted, expected)
            found = True
            break
        self.assertTrue(found, 'expected at least one emitted ascii-nul-v1 symbol')

    # -- (c) every pointer32/offset16 ref resolves to a named target -----

    def test_every_pointer_ref_resolves_to_a_named_target(self):
        table = self.aux['table']
        components = self.aux['components']
        symbols = self.aux['symbols']
        resolver = dg.PointerResolver(table, symbols)
        total_refs = 0
        for c in components:
            if c['kind'] != 'data':
                continue
            for ref in c.get('refs', []):
                total_refs += 1
                # Must not raise, and must land inside a claimed span with a
                # real primary name.
                sym, local = resolver.resolve(ref['target'], ref.get('addend', 0))
                self.assertIsNotNone(sym['primary'])
                self.assertGreaterEqual(local, 0)
                self.assertLess(local, sym['size'])
        self.assertEqual(total_refs, self.report['pointer_refs_total'])
        self.assertGreater(total_refs, 0)

    def test_game_data_emission_did_not_raise_and_resolved_all_pointers(self):
        # generate() ran emit_game_data() in setUpClass; describe_and_emit_component
        # raises ValueError on any unresolved/misshapen pointer target, so
        # simply reaching here with files on disk is itself part of the
        # proof -- this test just pins the observable counts. Objects are
        # symbol-driven (a component can be split into several objects, or
        # merged with its neighbors, or produce none at all if nothing
        # names any offset in it and something wider swallows it), so the
        # count no longer needs to equal len(components) 1:1; it only needs
        # to be in the right ballpark and every component-count bucket
        # needs to add up against the *component* totals it was drawn from.
        gd = self.report['game_data']
        self.assertGreater(gd['emitted'], 0)
        self.assertEqual(gd['skipped_code_owned'],
                          sum(1 for c in self.aux['components'] if c['kind'] == 'code_owned'))
        self.assertEqual(gd['skipped_toolchain'],
                          sum(1 for c in self.aux['components'] if c['kind'] == 'toolchain_opaque'))

    # -- output files exist and are well-formed ---------------------------

    def test_output_files_written(self):
        gen = self.out_root / 'portable/generated'
        for name in ('game_data.h', 'game_data.c', 'game_state.h', 'game_state.c', 'symbols.json'):
            path = gen / name
            self.assertTrue(path.exists(), f'{name} was not written')
            self.assertGreater(path.stat().st_size, 0, f'{name} is empty')
        state_map = self.out_root / 'docs/portable/state-map.md'
        self.assertTrue(state_map.exists())
        self.assertGreater(state_map.stat().st_size, 0)

    def test_symbols_json_is_well_formed_and_matches_report(self):
        import json
        doc = self.aux['symbols_doc']
        self.assertEqual(doc['data_len'], dg.DATA_LEN)
        self.assertEqual(doc['bss_len'], dg.BSS_LEN)
        self.assertEqual(len(doc['symbols']), len(self.aux['symbols']))
        # round-trips through JSON on disk too
        on_disk = json.loads((self.out_root / 'portable/generated/symbols.json').read_text())
        self.assertEqual(on_disk['data_len'], dg.DATA_LEN)

    def test_no_duplicate_top_level_identifiers_between_data_and_state(self):
        import re
        gen = self.out_root / 'portable/generated'
        names = []
        for fn in ('game_data.h', 'game_state.h'):
            text = (gen / fn).read_text(encoding='utf-8')
            names += re.findall(r'^extern\s+(?:struct\s+\w+\s+)?[\w*\s]+?\b(\w+)(?:\[|;)',
                                 text, re.M)
            names += re.findall(r'^#define\s+(\w+)\s+', text, re.M)
        dupes = {n for n in names if names.count(n) > 1}
        self.assertEqual(dupes, set(), f'duplicate top-level identifiers: {dupes}')

    def test_no_unowned_objects_collide_with_state_ownership(self):
        owned = dg.load_state_ownership()
        for s in self.aux['symbols']:
            if s['owned_by'] is not None:
                self.assertIn(s['owned_by'], owned)
                self.assertEqual(s['definition_site'], 'subsystem-owned')

    # -- deterministic ordering -------------------------------------------

    def test_generation_is_deterministic(self):
        out2 = Path(tempfile.mkdtemp())
        try:
            self.full_inventory(out2)
            gen1 = self.out_root / 'portable/generated'
            gen2 = out2 / 'portable/generated'
            for name in ('game_data.h', 'game_data.c', 'game_state.h', 'game_state.c',
                         'symbols.json'):
                self.assertEqual((gen1 / name).read_bytes(), (gen2 / name).read_bytes(),
                                  f'{name} is not deterministic across runs')
        finally:
            import shutil
            shutil.rmtree(out2, ignore_errors=True)

    def test_generation_is_deterministic_across_processes(self):
        # test_generation_is_deterministic above only proves determinism
        # WITHIN one interpreter, where PYTHONHASHSEED is fixed for the
        # whole process -- it can't catch output that depends on
        # hash-randomized set iteration order, which varies between
        # separate `python` invocations unless PYTHONHASHSEED is pinned.
        # Run the generator in two real subprocesses with two different,
        # explicit hash seeds and require byte-identical output; this is
        # what actually matters for `python tools/portable/datagen.py`
        # not producing spurious diffs on every regeneration.
        script = (
            "import sys; from pathlib import Path; "
            "sys.path.insert(0, {tp!r}); import datagen as dg; "
            "dg.generate(out_generated=Path({gen!r}), out_docs=Path({docs!r}), verbose=False)"
        )
        tools_portable = str(Path(dg.__file__).resolve().parent)
        outs = []
        for seed in ('1', '98765'):
            out_dir = Path(tempfile.mkdtemp())
            outs.append(out_dir)
            gen_dir = out_dir / 'portable/generated'
            docs_dir = out_dir / 'docs/portable'
            env = dict(os.environ, PYTHONHASHSEED=seed)
            code = script.format(tp=tools_portable, gen=str(gen_dir), docs=str(docs_dir))
            result = subprocess.run([sys.executable, '-c', code], env=env,
                                     capture_output=True, text=True)
            self.assertEqual(result.returncode, 0,
                              f'generator subprocess (PYTHONHASHSEED={seed}) failed:\n'
                              f'{result.stdout}\n{result.stderr}')
        try:
            gen1, gen2 = (o / 'portable/generated' for o in outs)
            docs1, docs2 = (o / 'docs/portable' for o in outs)
            for name in ('game_data.h', 'game_data.c', 'game_state.h', 'game_state.c',
                         'symbols.json'):
                self.assertEqual((gen1 / name).read_bytes(), (gen2 / name).read_bytes(),
                                  f'{name} is not deterministic across separate processes '
                                  '(PYTHONHASHSEED=1 vs PYTHONHASHSEED=98765): a `set()` in '
                                  'the alias-name path is probably being iterated unsorted')
            self.assertEqual((docs1 / 'state-map.md').read_bytes(),
                              (docs2 / 'state-map.md').read_bytes(),
                              'state-map.md is not deterministic across separate processes')
        finally:
            import shutil
            for o in outs:
                shutil.rmtree(o, ignore_errors=True)

    # -- supervisor rules A-H (derivation-warning resolutions) ------------

    def test_zero_remaining_derivation_warnings(self):
        # Every one of the original 11 derivation warnings has a specific
        # supervisor-approved resolution (rules A-H); none of them should
        # still be falling back to a generic "conflict" warning.
        self.assertEqual(self.report['warnings'], 0, self.aux['warnings'])

    def test_rule_a_segment_half_pointers_are_real_pointers_not_split(self):
        # int8_saved_vector / rect_queue_write_ptr / gc0ba / ui_gfx_blob /
        # gc5da: a name 2 bytes after a 4-byte far/interrupt pointer is that
        # pointer's own segment word, absorbed (not a separate object).
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        # rect_queue_write_ptr/ui_gfx_blob are subsystem-owned (portable/gfx
        # /resource define them); their span/pointer-ness still comes from
        # this resolution, but the emitted display type (with the trailing
        # `*`) only exists for the ones this generator actually emits.
        cases = {
            'int8_saved_vector': ('void', 2938, 4, True),
            'rect_queue_write_ptr': ('dos_char', 16580, 4, False),
            'gc0ba': ('dos_char', 49338, 4, True),
            'ui_gfx_blob': ('dos_char', 50634, 4, False),
            'gc5da': ('dos_char', 50650, 4, True),
        }
        for name, (base_type, offset, size, emitted) in cases.items():
            sym = by_primary[name]
            self.assertEqual(sym['offset'], offset, name)
            self.assertEqual(sym['size'], size, name)
            self.assertTrue(sym['is_ptr'], name)
            expected = f'{base_type} *' if emitted else base_type
            self.assertEqual(sym['c_type'], expected, name)
        # The absorbed +2 names never got their own symbol.
        absorbed = {'g0b7c', 'g40c6', 'gc0bc', 'gc5cc', 'gc5dc', 'dialog_backdrop_save_size'}
        primaries = {s['primary'] for s in self.aux['symbols']}
        for name in absorbed:
            self.assertNotIn(name, primaries, f'{name} should have been absorbed, not emitted')
        self.assertGreaterEqual(len(self.aux['extra']['segment_half']), 5)
        # rule A/H: emitted as `void *`/`TYPE *`, never a function-pointer
        # type. int8_saved_vector is DATA (always generated); gc0ba/gc5da
        # are BSS and not subsystem-owned, so they are also emitted by us.
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('extern void *int8_saved_vector;', header)
        state_header = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        self.assertIn('extern dos_char *gc0ba;', state_header)
        self.assertIn('extern dos_char *gc5da;', state_header)

    def test_rule_b_interior_alias_is_a_field_expression_macro(self):
        # gc563 lands exactly on slot_table[9].text[0]; slot_table stays a
        # full struct c470_record[10], gc563 becomes a #define expression.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        slot_table = by_primary['slot_table']
        self.assertEqual(slot_table['c_type'], 'struct c470_record[10]')
        self.assertEqual(slot_table['dims'], [10])
        self.assertEqual(slot_table['size'], 270)
        self.assertNotIn('gc563', {s['primary'] for s in self.aux['symbols']})
        reports = self.aux['extra']['interior_alias']
        gc563 = next(r for r in reports if r['name'] == 'gc563')
        self.assertEqual(gc563['expr'], '(slot_table[9].text[0])')
        state_header = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        self.assertIn('#define gc563 (slot_table[9].text[0])', state_header)

    def test_rule_c_multidim_array_clips_outer_dimension_keeps_stride(self):
        # int wig[24][12] only has 288 bytes before the next real symbol;
        # rule C clips the outer dimension to 12 rows, keeps the 12-int
        # (24-byte) row stride HITTEST.C's idx*0x18 indexing relies on.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        wig = by_primary['wig']
        self.assertEqual(wig['c_type'], 'dos_int[12][12]')
        self.assertEqual(wig['dims'], [12, 12])
        self.assertEqual(wig['size'], 288)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('extern dos_int wig[12][12];', header)

    def test_rule_g_jmp_buf_uses_host_setjmp(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        sym = by_primary['game_abort_jmpbuf']
        self.assertEqual(sym['c_type'], 'jmp_buf')
        self.assertEqual(sym['size'], 20)  # historical Turbo C jmp_buf size
        header = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        self.assertIn('#include <setjmp.h>', header)
        self.assertIn('extern jmp_buf game_abort_jmpbuf;', header)
        # Never `jmp_buf name[N]` -- jmp_buf is already an array type in C.
        self.assertNotIn('jmp_buf game_abort_jmpbuf[', header)

    def test_rule_d_and_e_array_rounding(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        # Rule D (floor): gca6d, 23 measured bytes / 2-byte dos_uint -> 11
        # elements (22 bytes), 1 leftover byte left unclaimed.
        gca6d = by_primary['gca6d']
        self.assertEqual(gca6d['c_type'], 'dos_uint[11]')
        self.assertEqual(gca6d['dims'], [11])
        self.assertEqual(gca6d['size'], 22)
        # Rule D special case: g13ef is really a scalar (SLOTMENU.C) even
        # though LEVEL.C spells it as an unsized array.
        g13ef = by_primary['g13ef']
        self.assertEqual(g13ef['dims'], [1])
        self.assertEqual(g13ef['size'], 2)
        self.assertTrue(any('g13ef' in n for n in self.aux['extra']['porting_notes']))
        # Rule E (ceil): ga5e rounds UP to 6 whole 35-byte records (210
        # bytes), documented as overlapping the next object.
        ga5e = by_primary['ga5e']
        self.assertEqual(ga5e['c_type'], 'struct ga5e_entry[6]')
        self.assertEqual(ga5e['dims'], [6])
        self.assertEqual(ga5e['size'], 210)

    def test_rule_f_storage_alias_union(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        union = by_primary['sound_instrument_region']
        self.assertEqual(union['offset'], 0x2fd2)
        self.assertEqual(union['size'], 1924)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('#define ui_panel_glyph_records ((struct g2fd2_entry *)(sound_instrument_region))',
                       header.replace('  ', ' '))
        self.assertIn('DATA_012C03_SOUND_INSTRUMENTS_s', header)

    # -- supervisor round 4: sound split + emit_qualifiers -----------------

    def test_sound_component_is_symbol_split(self):
        # DATA_01139E_SOUND must no longer be one opaque struct with
        # `#define sound_enabled DATA_01139E_SOUND`; every SOUND.H name
        # becomes its own typed object, the 38 pointer refs become
        # pointer-typed sound_dispatch_XXXX arrays, and the unnamed gaps
        # become sound_region_XXXX byte arrays -- with zero straddle
        # warnings and the whole 1832-byte span still exactly covered.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        self.assertNotIn('DATA_01139E_SOUND', by_primary)  # no monolithic object any more
        for name in ('sound_enabled', 'snd_on', 'music_enabled', 'mus_flag', 'snd_flag2',
                     'snd_backend_mode', 'snd_nvoices', 'snd_mode', 'snd_hi', 'opl_port'):
            sym = by_primary[name]
            self.assertIn(sym['c_type'], ('dos_int', 'dos_uint'), name)
            self.assertEqual(sym['dims'], [], name)
            self.assertEqual(sym['component_id'], 'DATA_01139E_SOUND', name)
        for name, count in (('v_b', 4), ('voice_stream_cursor_table', 4),
                            ('voice_stream_base_table', 4), ('v_ctr', 4), ('v_hold', 4),
                            ('v_len', 4), ('voice_rest_table', 4), ('notetab', 12)):
            self.assertEqual(by_primary[name]['dims'], [count], name)
        # The 38 refs: two note-bank pointers (grouped, since neither is
        # individually named) + the 36-entry dispatch table.
        dispatch = by_primary['sound_dispatch_182C']
        self.assertEqual(dispatch['is_ptr'], True)
        self.assertEqual(dispatch['dims'], [2])
        big_dispatch = by_primary['sound_dispatch_1832']
        self.assertEqual(big_dispatch['dims'], [36])
        total_refs = sum(len(s.get('refs', [])) for s in self.aux['symbols']
                         if s['component_id'] == 'DATA_01139E_SOUND')
        self.assertEqual(total_refs, 38)
        # Full coverage, no gaps: every sound sub-symbol's span is
        # contiguous across the whole 1832-byte component.
        sound_syms = sorted((s for s in self.aux['symbols']
                             if s['component_id'] == 'DATA_01139E_SOUND'),
                            key=lambda s: s['offset'])
        cursor = 0x176E
        for s in sound_syms:
            self.assertEqual(s['offset'], cursor, s['primary'])
            cursor += s['size']
        self.assertEqual(cursor, 0x176E + 1832)
        # No pointer ref ever straddled a named object's boundary.
        self.assertEqual([w for w in self.aux['warnings'] if 'straddles' in w], [])
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('extern dos_int sound_enabled;', header)
        self.assertIn('extern void *sound_dispatch_1832[36];', header)

    def test_sound_request_count_is_dos_int(self):
        # Explicitly asked for by the supervisor: DS:237C, outside the
        # sound component entirely, unaffected by the split.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        sym = by_primary['sound_request_count']
        self.assertEqual(sym['offset'], 0x237C)
        self.assertEqual(sym['c_type'], 'dos_int')

    def test_emit_qualifiers_applied_to_declaration_and_definition(self):
        # tools/portable/state_ownership.json's emit_qualifiers.timer_ticks
        # = "volatile" must land on both the extern decl and the definition.
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertIn('extern volatile dos_ulong timer_ticks;', header)
        self.assertIn('volatile dos_ulong timer_ticks = 0;', source)
        # Nothing else picked up a qualifier it shouldn't have.
        qualifiers = dg.load_emit_qualifiers()
        self.assertEqual(qualifiers, {'timer_ticks': 'volatile'})

    # -- supervisor round 5: finish the structural-component splits -------

    def test_sound_instruments_interior_names_are_macro_views(self):
        # DATA_012C03_SOUND_INSTRUMENTS's 6 interior names become macro
        # casts into the same sound_instrument_region storage rule F
        # already established for ui_panel_glyph_records -- no separate
        # top-level objects (would duplicate the overlapping storage).
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        for name in ('voice_byte_table', 'g2fe4', 'g2ff6', 'g3008', 'g301a', 'g3044', 'g3752'):
            self.assertNotIn(name, by_primary, name)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('#define voice_byte_table ((dos_char *)(sound_instrument_region + 18))', header)
        self.assertIn('#define g3752 (*(dos_long *)(sound_instrument_region + 1920))', header)
        self.assertIn('#define ui_panel_glyph_records ((struct g2fd2_entry *)(sound_instrument_region))',
                       header)

    def test_typed_data_interior_names_are_field_or_byte_cast_macros(self):
        # gb31 lands exactly on DATA_01075A_FILE_ERROR_CONTROL's (gb2a's)
        # own `.text` pointer field: a NAMED field-expression macro
        # (`gb2a.text`), never a raw historical-byte-offset cast -- the
        # portable struct's pointers are 8 bytes now, not the historical
        # 4, so a byte-offset cast through a pointer-bearing struct reads
        # the wrong bytes (the exact crash class bring-up hit in
        # menu_list_draw). g235d (not pointer-bearing) still gets the
        # plain byte-cast macro, which is safe for a non-pointer field.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        gb2a = by_primary['gb2a']
        self.assertEqual(gb2a['c_type'], 'struct dialog')
        self.assertEqual(gb2a['size'], 20)
        for name in ('gb31', 'g235d'):
            self.assertNotIn(name, by_primary, name)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('#define gb31 (gb2a.text)', header)
        self.assertNotIn('#define gb31 (*(dos_char **)', header)

    def test_pointer_bearing_records_get_a_layout_override_not_byte_cast_macros(self):
        # DATA_010924_MENU_DESCRIPTORS (menu_list_draw's crash): a byte-
        # offset macro is unsafe for ANY record containing pointer fields,
        # since the portable struct's 8-byte pointers shift every offset
        # after the first one. g0d36/g0d78 (struct menu_catalog) and
        # menu_records_0CFA/menu_records_0D3C (struct menu_record[3]) are
        # now real, independently-initialized objects -- not macros.
        # Likewise g1670 (a second, unrelated struct dialog living inside
        # DATA_01129F_LEVEL_CONTROL) is its own `struct dialog g1670`.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        for name in ('g0d36', 'g0d78', 'menu_records_0CFA', 'menu_records_0D3C', 'g1670', 'g1684'):
            self.assertIn(name, by_primary, name)
        g0d36, g0d78 = by_primary['g0d36'], by_primary['g0d78']
        self.assertEqual(g0d36['c_type'], 'struct menu_catalog')
        self.assertEqual(g0d78['c_type'], 'struct menu_catalog')
        records0 = by_primary['menu_records_0CFA']
        self.assertEqual(records0['c_type'], 'struct menu_record[3]')
        g1670 = by_primary['g1670']
        self.assertEqual(g1670['c_type'], 'struct dialog')
        self.assertEqual(g1670['size'], 20)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertIn('extern struct menu_catalog g0d36;', header)
        self.assertIn('extern struct menu_record menu_records_0CFA[3];', header)
        self.assertIn('extern struct dialog g1670;', header)
        self.assertNotIn('#define g0d36 (*', header)
        self.assertNotIn('#define g1670 (*', header)
        # The catalog's `.records` points at the record array itself
        # (array decay, not a byte offset), and each record's pointer
        # fields resolve through the component's own refs.
        self.assertIn('struct menu_catalog g0d36 = { .count = 3, '
                      '.records = (struct menu_record *)menu_records_0CFA };', source)
        # The two code-pointer tables the records' `.callbacks` fields
        # point at (menu_f2_handlers etc.) resolve to real ported function
        # names, same mechanism as g12a1.
        self.assertIn('void (*menu_f2_handlers[4])(void) = {', source)
        self.assertIn('(void (*)(void))help_topic_keyboard_show', source)

    def test_pointer_records_components_become_one_dialog_per_record(self):
        # DATA_010FA5_RECORDS (6 records) and DATA_011D90_RECORDS (8
        # records) are no longer one struct-array each: every 20-byte
        # record is its own `struct dialog`, named by whatever historical
        # symbol lands on that record (else dialog_XXXX by DS offset), with
        # designated initializers and resolved pointer fields exactly like
        # gb2a. Neither component id survives as a #define (nothing points
        # at either by its own id). `menu_empty_record` (DS:13C5, source
        # (vii): docs/current/interface-conflicts.json/SLOTMENU.C:185) is
        # the historical name for what would otherwise be the one record
        # with no name from any other source -- it replaces the DS-offset
        # fallback entirely, so all 14 records now have a real name.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        named_records = ('dialog_player_name_entry', 'dialog_player_name_full',
                         'dialog_slot_delete_confirm', 'menu_empty_record', 'dialog_quit_confirm',
                         'dialog_toggle_music', 'dialog_toggle_sound', 'dialog_toggle_option',
                         'dialog_select_quit_confirm', 'dialog_select_menu_confirm',
                         'dialog_slot_backup_list', 'dialog_slot_list',
                         'dialog_select_restart_confirm')
        for name in named_records:
            sym = by_primary[name]
            self.assertEqual(sym['c_type'], 'struct dialog', name)
            self.assertEqual(sym['size'], 20, name)
            self.assertIn(sym['component_id'], ('DATA_010FA5_RECORDS', 'DATA_011D90_RECORDS'), name)
        # Exactly 14 ptrrec-dialog records total (6 + 8); none is left
        # using the raw DS-offset `dialog_XXXX` fallback spelling any more.
        ptrrec_records = [s for s in self.aux['symbols'] if s.get('emit_path') == 'ptrrec-dialog']
        self.assertEqual(len(ptrrec_records), 14)
        self.assertFalse(any(re.match(r'^dialog_[0-9A-F]{4}$', s['primary']) for s in ptrrec_records),
                          [s['primary'] for s in ptrrec_records])
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertNotIn('#define DATA_010FA5_RECORDS ', header)
        self.assertNotIn('#define DATA_011D90_RECORDS ', header)
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertIn('struct dialog dialog_player_name_entry = {', source)

    # -- gc6c3 bug report: `T name[][N]` outer dimension from span --------

    def test_multidim_array_outer_dimension_from_span(self):
        # gc6c3 (DS:C6C3) is declared `unsigned char gc6c3[][24]` in
        # MUSIC.C: the outer dimension is unspecified, so it must be
        # filled in from the measured 600-byte span (600 / 24 = 25 rows)
        # instead of being emitted as a bare `dos_uchar gc6c3[24]` (which
        # silently dropped the outer dimension and the other 576 bytes).
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        gc6c3 = by_primary['gc6c3']
        self.assertEqual(gc6c3['c_type'], 'dos_uchar[25][24]')
        self.assertEqual(gc6c3['dims'], [25, 24])
        self.assertEqual(gc6c3['size'], 600)
        # gc6c3 lives past DATA_LEN (DS:C6C3), so it is a BSS object and is
        # declared in game_state.h, not game_data.h.
        state_header = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        self.assertIn('extern dos_uchar gc6c3[25][24];', state_header)

        # Bonus regression: hex-literal inner dimensions (`char
        # gc136[][240]`, PUZZLE.C -- 240 is decimal here, but BOARD.C spells
        # several siblings as `[0xe2]`/`[0x82]`/`[0xbb]`/`[0x62]`) must not
        # be silently dropped by decimal-only dimension parsing either.
        # a6f2a (DS:6F2A, BOARD.C's `char a6f2a[][0xe2]`) is the clearest
        # hex case: 904 measured bytes / 226 (0xe2) = 4 rows.
        a6f2a = by_primary['a6f2a']
        self.assertEqual(a6f2a['c_type'], 'dos_char[4][226]')
        self.assertEqual(a6f2a['dims'], [4, 226])
        self.assertEqual(a6f2a['size'], 904)

        # gc136 (DS:C136, PUZZLE.C's `char gc136[][240]`): 480 / 240 = 2.
        gc136 = by_primary['gc136']
        self.assertEqual(gc136['c_type'], 'dos_char[2][240]')
        self.assertEqual(gc136['dims'], [2, 240])
        self.assertEqual(gc136['size'], 480)

        # ga22 (DS:0A22, RESOURCE.C's `char ga22[][16]`): 48 / 16 = 3.
        ga22 = by_primary['ga22']
        self.assertEqual(ga22['c_type'], 'dos_char[3][16]')
        self.assertEqual(ga22['dims'], [3, 16])
        self.assertEqual(ga22['size'], 48)

        # None of these four should have produced a floor/ceil-rounding
        # warning of their own: every span here divides its row size
        # evenly (unlike e.g. gca6d, which genuinely floor-rounds).
        for name in ('gc6c3', 'a6f2a', 'gc136', 'ga22'):
            self.assertFalse(
                any(e['name'] == name for e in self.aux['extra']['floor_arrays']),
                f'{name} should reshape exactly, not floor-round')
            self.assertFalse(
                any(e['name'] == name for e in self.aux['extra']['ceil_arrays']),
                f'{name} should reshape exactly, not ceil-round')

    # -- source (vii): docs/current/interface-conflicts.json --------------

    def test_interface_conflicts_source_names_offsets_and_interior_fields(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        # menu_empty_record (DS:13C5): the historical name for what would
        # otherwise be the DS-offset `dialog_13C5` fallback.
        rec = by_primary['menu_empty_record']
        self.assertEqual(rec['offset'], 0x13C5)
        self.assertEqual(rec['c_type'], 'struct dialog')
        # g13b8 (DS:13B8) is an interior alias of dialog_slot_delete_confirm's
        # own .text field (sub-offset 7), not a separate object.
        self.assertNotIn('g13b8', by_primary)
        ia = {x['name']: x for x in self.aux['extra']['interior_alias']}
        self.assertEqual(ia['g13b8']['expr'], '(dialog_slot_delete_confirm.text)')

    # -- datagen_overrides.json --------------------------------------------

    def test_overrides_file_g22f0_struct_input_resolved_initializer(self):
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertIn('extern struct input g22f0;', header)
        self.assertIn('#include "game_funcs.h"', header)
        self.assertIn(
            'struct input g22f0 = { .title = NULL, .flag = 0, '
            '.records = (dos_char **)gc5ce, .count = 0, .a = 11, .b = 14, .c = 285, .d = 11 };',
            source)

    def test_overrides_file_actor_record_table_and_gc132_tile_aliases(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        # actor_record_table now lives inside the level_state_block
        # aggregate (see test_aggregate_override_...) as a view macro, not
        # its own top-level object.
        self.assertNotIn('actor_record_table', by_primary)
        tile = by_primary['gc132_tile']
        self.assertEqual(tile['offset'], 0xC132)
        self.assertEqual(tile['c_type'], 'struct gc316_tile')
        header = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        self.assertIn(
            '#define actor_state_table ((struct gb3af_entry *)(level_state_block + 1))', header)
        self.assertIn('#define gb3af ((struct gb3af_entry *)(level_state_block + 1))', header)
        self.assertIn('#define puzzle_held_piece (gc132_tile.kind)', header)
        self.assertIn('#define gc133 (gc132_tile.rot)', header)
        self.assertNotIn('puzzle_held_piece[', header)

    def test_aggregate_override_keeps_whole_block_copy_zero_safe(self):
        # GAME.C's `setmem(actor_record_table, 0xBB8, 0)` /
        # `movmem(ui_gfx_shadow_a + d + 0x2754, actor_record_table, 0xBB8)`
        # and `movmem(ui_gfx_shadow_a, g4374, 0x2750)` treat these two BSS
        # spans as ONE block each; splitting them into separate objects
        # (as the ordinary symbol-driven walk would) makes a whole-block
        # copy/zero overrun. The "aggregate" override keeps each span ONE
        # raw `uint8_t NAME[LEN]` object; every historical name inside
        # becomes a typed pointer VIEW macro instead.
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        level_block = by_primary['level_state_block']
        self.assertEqual(level_block['offset'], 0xB3AE)
        self.assertEqual(level_block['size'], 0xBB8)
        board_block = by_primary['board_state_block']
        self.assertEqual(board_block['offset'], 0x4374)
        self.assertEqual(board_block['size'], 0x2750)
        header = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        self.assertIn('extern uint8_t level_state_block[3000];', header)
        self.assertIn('extern uint8_t board_state_block[10064];', header)
        self.assertIn('#define actor_record_table ((dos_uchar *)(level_state_block + 0))', header)
        self.assertIn('#define gb52f ((dos_int *)(level_state_block + 385))', header)
        # gb6cf/b4375/b4376 are single-byte scalars in the historical
        # source (`extern unsigned char b4374, b4375, b4376;`, `gb6cf =
        # 0;` / `while(!gb6cf)`, `cursor_x = b4375;`) -- a dereferenced
        # scalar view, not a bare pointer (which would make `gb6cf = 0` a
        # compile error and `!gb6cf` always false). b4374/g4374 are the
        # ONE exception: portable/game/game.c and asm_sprites.c already
        # index them (`b4374[0]`, `b4374[operand]`) and use g4374 as
        # movmem's whole-block base, so they need the array/pointer form
        # despite being declared as a scalar historically -- an explicit
        # `"count": 1` in the override JSON forces that.
        self.assertIn('#define gb6cf (*(dos_uchar *)(level_state_block + 801))', header)
        self.assertIn('#define b4374 ((dos_uchar *)(board_state_block + 0))', header)
        self.assertIn('#define g4374 ((dos_uchar *)(board_state_block + 0))', header)
        self.assertIn('#define b4375 (*(dos_uchar *)(board_state_block + 1))', header)
        self.assertIn('#define b4376 (*(dos_uchar *)(board_state_block + 2))', header)
        # Arrays/structs stay plain pointer views (array-index-compatible).
        self.assertIn('#define b4377 ((dos_uchar *)(board_state_block + 3))', header)
        self.assertIn('#define g43b4 ((struct record3e8 *)(board_state_block + 64))', header)
        for name in ('actor_record_table', 'actor_state_table', 'gb52f', 'gb6cf', 'b4374', 'b4375',
                     'b4376', 'b4377', 'b437a', 'b4380', 'b4386', 'b438c', 'b4396', 'b43a0',
                     'b43aa', 'g43b4', 'gb3af', 'gb3ae', 'g0b3ae', 'g4374'):
            self.assertNotIn(name, by_primary, name)

    # -- weak names do not terminate spans ---------------------------------

    def test_weak_names_do_not_terminate_undimensioned_arrays(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        xa, ya = by_primary['xa'], by_primary['ya']
        self.assertEqual((xa['c_type'], xa['dims']), ('dos_int[5]', [5]))
        self.assertEqual((ya['c_type'], ya['dims']), ('dos_int[5]', [5]))
        self.assertEqual(ya['offset'] - xa['offset'], 10)
        ia = {x['name']: x for x in self.aux['extra']['interior_alias']}
        self.assertEqual(ia['g8bec']['expr'], '(xa[1])')
        self.assertEqual(ia['g8bee']['expr'], '(xa[2])')
        self.assertEqual(ia['t4']['expr'], '(buf[1])')
        # buf/gbfee: one real object at DS:BFEE, 22 far-pointer elements.
        buf = by_primary['buf']
        self.assertEqual(buf['offset'], 0xBFEE)
        self.assertEqual(buf['dims'], [22])
        self.assertNotIn('gbfee', by_primary)

    # -- struct sizes (point 3) ---------------------------------------------

    def test_struct_typed_bss_arrays_use_the_real_struct_not_uint8(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        g0dcc = by_primary['g0dcc']
        self.assertEqual(g0dcc['c_type'], 'struct g0dcc_entry[40]')
        self.assertEqual(g0dcc['size'], 960)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('extern struct g0dcc_entry g0dcc[40];', header)
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertIn('struct g0dcc_entry g0dcc[40] = {', source)
        self.assertNotIn('uint8_t g0dcc[', header)

    # -- code-pointer tables (point 2) --------------------------------------

    def test_code_pointer_table_resolves_to_ported_function_names(self):
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        g12a1 = by_primary['g12a1']
        self.assertEqual(g12a1['offset'], 0x12A1)
        self.assertEqual(g12a1['size'], 12)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertIn('extern void (*g12a1[6])(void);', header)
        for fn in ('roundend_draw_marker', 'marker_cell_draw_highlight', 'marker_cell_draw_plain',
                   'score_panel_draw', 'f99a2', 'f9962'):
            self.assertIn(f'(void (*)(void)){fn}', source)
        self.assertIn('#include "game_funcs.h"', source)

    # -- storage owned by a run ---------------------------------------------

    def test_run_owned_storage_is_not_emitted_and_checked_in_files_are_current(self):
        retired = dg.run_owned_names()
        with tempfile.TemporaryDirectory() as work:
            generated, docs = Path(work) / 'generated', Path(work) / 'docs'
            _, aux = dg.generate(generated, docs, verbose=False)
            for path in generated.iterdir():
                self.assertEqual(path.read_bytes(), (dg.GENERATED_DIR / path.name).read_bytes(), path.name)
            self.assertEqual((docs / 'state-map.md').read_bytes(), (dg.DOCS_DIR / 'state-map.md').read_bytes())
            emitted = (generated / 'game_data.h').read_text('utf-8') + (generated / 'game_state.h').read_text('utf-8')
        # The standalone debug menu still has its own dialog_box_w in dialog.c.
        emitted = '\n'.join(line for line in emitted.splitlines() if 'defined in portable/game/' not in line)
        by_primary = {s['primary']: s for s in aux['symbols']}
        self.assertLessEqual(retired, by_primary.keys())
        for name in retired:
            self.assertEqual(by_primary[name]['definition_site'], 'run-owned', name)
            self.assertIsNone(re.search(rf'^extern .*\b{name}\b[^/]*;', emitted, re.M), name)

    # -- ported-C-owned DATA (point 5) --------------------------------------

    def test_ported_c_owned_data_gets_extern_declarations(self):
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        self.assertIn('extern dos_int gb80;  /* defined in portable/game/prompts.c */', header)
        self.assertIn(
            'extern dos_int music_track_handle;  /* defined in portable/game/rescache.c */', header)
        # Never a SECOND definition -- game_data.c must not define these
        # (the ported .c file already does).
        source = (self.out_root / 'portable/generated/game_data.c').read_text('utf-8')
        self.assertNotIn('dos_int gb80 =', source)

    def test_ported_c_owned_declarations_do_not_need_a_known_offset(self):
        # PROMPTS.C's own block: `dos_int gb80 = 4; dos_char energy_meter = 4;
        # dos_int hud_prompt_kind = 0; dos_int gb85 = 0;` -- only gb80 has a
        # DS offset from any of the 7 symbol sources (per
        # portable/game/hud.c's own blocking comment, the other three have
        # none at all), but the ported .c file is the owner regardless, so
        # ALL FOUR must get an extern declaration.
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        for decl in ('extern dos_char energy_meter;  /* defined in portable/game/prompts.c */',
                     'extern dos_int hud_prompt_kind;  /* defined in portable/game/prompts.c */',
                     'extern dos_int gb85;  /* defined in portable/game/prompts.c */'):
            self.assertIn(decl, header)
        by_primary = {s['primary']: s for s in self.aux['symbols']}
        # These three genuinely have no generated symbol of their own.
        for name in ('energy_meter', 'hud_prompt_kind', 'gb85'):
            self.assertNotIn(name, by_primary)
            self.assertNotIn(name, {a for s in self.aux['symbols'] for a in s['aliases']})
        # The report records them with offset/component_id both None.
        report_by_name = {e['name']: e for e in self.report['game_data']['ported_c_owned']}
        for name in ('energy_meter', 'hud_prompt_kind', 'gb85'):
            self.assertIsNone(report_by_name[name]['offset'], name)
            self.assertIsNone(report_by_name[name]['component_id'], name)
            self.assertEqual(report_by_name[name]['file'], 'portable/game/prompts.c', name)
        # gb80 DOES have a known offset, and it's still reported.
        self.assertEqual(report_by_name['gb80']['offset'], 0x0B80)

    def test_ported_c_owned_report_marks_unknown_offsets_in_state_map(self):
        state_map = (self.out_root / 'docs/portable/state-map.md').read_text('utf-8')
        self.assertIn('`energy_meter` | (unknown) | (unknown) | `portable/game/prompts.c`',
                      state_map)
        self.assertIn('`gb80` | 0x0b80 |', state_map)

    # -- short/field-colliding alias macros are never emitted -------------

    def test_short_alias_names_get_no_define_macro(self):
        # f1/f2 (sound_enabled/music_enabled), t3/t4 (gbfde/buf[1]),
        # err/cur (slot_select_error/slot_used_count), tbl (slot_table),
        # off (gca62) -- all under 4 characters -- must never become
        # object-like `#define` macros (they would rewrite any unrelated
        # `f1`/`err`/... identifier -- a struct field, a local -- in every
        # ported .c file that includes the header).
        short_names = {e['name'] for e in self.aux['extra']['short_aliases']}
        for name in ('f1', 'f2', 't3', 't4', 'err', 'cur', 'tbl', 'off'):
            self.assertIn(name, short_names, name)
            self.assertTrue(len(name) < 4, name)
        header = (self.out_root / 'portable/generated/game_data.h').read_text('utf-8')
        state = (self.out_root / 'portable/generated/game_state.h').read_text('utf-8')
        combined = header + state
        for name in short_names:
            self.assertNotIn(f'#define {name} ', combined, name)
        state_map = (self.out_root / 'docs/portable/state-map.md').read_text('utf-8')
        self.assertIn('## Short aliases (no macro; use the primary name)', state_map)
        self.assertIn('| `f1` | `sound_enabled` | short (<4 chars) |', state_map)

    def test_alias_colliding_with_struct_field_name_gets_no_macro(self):
        # scan_struct_field_names() must find real field names from both
        # headers (game_structs.h AND game_funcs.h), independent of the
        # short-name rule.
        fields = dg.scan_struct_field_names()
        for f in ('kind', 'bitmap', 'flag', 'text', 'title', 'records', 'callbacks',
                  'count', 'label', 'width'):
            self.assertIn(f, fields, f)
        # alias_macro_block_reason blocks a same-named alias of ANY length.
        self.assertEqual(dg.alias_macro_block_reason('records', fields),
                         'collides with a struct field name (game_structs.h/game_funcs.h)')
        self.assertIsNone(dg.alias_macro_block_reason('gc5ce', fields))


if __name__ == '__main__':
    unittest.main()
