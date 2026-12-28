"""Contracts from the 21.39.4 executable and the Foundation hook harness."""
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
NATIVE = ROOT / 'native'
FACTORY = 'nodeBlockForEntry:responder:clientDataObservable:blockRegistry:blockRegistryProvider:'


class FeedAdTests(unittest.TestCase):
    def test_live_feed_hook_signatures(self):
        profile = json.loads((ROOT/'profiles/feed-ad-hooks.json').read_text(encoding='utf8'))
        expected = {(h['class_name'], h['selector'], h['kind']): re.sub(r'\d+', '', h['encoding'])
                    for h in profile['hooks']}
        self.assertEqual(len(expected), 13)
        seen = {}
        for filename in ('RVAdElements.inc', 'RVAdMutations.inc', 'RVDeArrowUI.inc'):
            source = (NATIVE/filename).read_text(encoding='utf8')
            for name, selector, abi, meta in re.findall(
                    r'RV(?:Ad|DAUI)Hook\(@"([^"]+)",\s*@"([^"]+)",\s*@"([^"]+)",\s*(YES|NO)', source):
                if filename == 'RVDeArrowUI.inc' and selector != FACTORY:
                    continue
                key = name, selector, '+' if meta == 'YES' else '-'
                self.assertNotIn(key, seen)
                seen[key] = abi
        self.assertEqual(seen, expected)

    def test_section_entry_filtered_before_projection_and_only_one_factory_call(self):
        src = (NATIVE/'RVDeArrowUI.inc').read_text(encoding='utf8')
        block = src.split('RVDAUIHook(@"ELMCellNode",@"' + FACTORY + '"', 1)[1].split('RVDisplaySetFactoryHook', 1)[0]
        steps = ['RVAdFactoryEntry(entry,responder,', 'suppressed ? nil : RVDAUIBind(',
                 'state ? RVDAUIProjectedEntry(state) : filtered', '(cls,sel,next,responder,observable,registry,provider)',
                 'if (suppressed) return RVDisplayObserveAdFactory(native,adState)', 'RVDANestedInput *nested']
        offsets = [block.index(s) for s in steps]
        self.assertEqual(offsets, sorted(offsets))
        self.assertEqual(block.count(')original)('), 1)

    def test_mutations_forward_native_arguments(self):
        src = (NATIVE/'RVAdMutations.inc').read_text(encoding='utf8')
        hooks = src.split('RVAdHook(@"YTInnerTubeCollectionViewController",')[1:]
        self.assertEqual(len(hooks), 9)
        for hook in hooks:
            with self.subTest(selector=hook.split('"')[1]):
                self.assertEqual(hook.count('RVAdMutationInput('), 1)
                self.assertEqual(hook.count(')original)('), 1)
                args = re.search(r'return \^\w*\(([^)]+)\)', hook)[1].split(',')
                names = [re.search(r'(\w+)$', arg)[1] for arg in args]
                source = re.search(r'RVAdMutationInput\(owner,(\w+),', hook)[1]
                self.assertIn(source, ('replacement','entries','contents'))
                names[names.index(source)] = 'filtered'
                names.insert(1, 'sel')
                forwarded = re.search(r'\)original\)\(([^)]+)\)', hook)[1].split(',')
                self.assertEqual(forwarded, names)

    @unittest.skipUnless(sys.platform == 'darwin', 'Requires macOS Foundation and CoreGraphics')
    def test_native_feed_hooks(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'feed_ads'
            subprocess.run(['xcrun','clang','-fobjc-arc','-fblocks','-Wall','-Wextra','-Werror',
                            '-Wno-unused-function','-Wno-unused-parameter',str(ROOT/'tests/feed_ads.m'),
                            '-framework','Foundation','-framework','CoreGraphics','-o',str(exe)],
                           check=True,timeout=90)
            result = subprocess.run([str(exe)],capture_output=True,text=True,check=True,timeout=30)
            self.assertIn('feed ad checks passed',result.stdout)
