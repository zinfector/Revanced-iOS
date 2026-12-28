"""Check speed control integration and execute the native row matcher on macOS."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class SpeedPresetTests(unittest.TestCase):
    def test_preset_uses_existing_player_queue(self):
        source = (ROOT/'native/RVSpeedPreset.inc').read_text(encoding='utf8')
        handler = source.split('- (void)chooseThreeX {')[1].split('@end')[0]
        self.assertLess(handler.index('[self stillAttached]'), handler.index('RVSpeedChoose('))
        self.assertIn('RVSpeedChoose(player,3.f,nil,RVSpeedPresetSource)', handler)
        self.assertIn('RVSpeedVisiblePlayer()==player && RVSpeedCurrent(player,video)', source)
        self.assertNotIn('setFloat:', source)
        self.assertNotIn('setPlaybackRateModel:', source)

    def test_preset_persistence_requires_player_readback(self):
        src = (ROOT/'native/RVSpeed.inc').read_text(encoding='utf8')
        self.assertIn('![source isEqual:RVSpeedPresetSource] && RVEnabled(@"remember_speed")', src)
        confirmed = src.split('if (state.epoch==epoch && [state.source isEqual:RVSpeedPresetSource]')[1]
        self.assertIn('RVSpeedThreeXConfirmed(RVSpeedObserved(current))', confirmed.split('setFloat:3.f')[0])

    @unittest.skipUnless(sys.platform == 'darwin', 'Requires macOS Foundation and CoreGraphics')
    def test_speed_sheet_geometry_and_readback(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'speed_preset'
            subprocess.run(['xcrun','clang','-fobjc-arc','-Wall','-Wextra','-Werror',
                            str(ROOT/'tests/speed_preset.m'),'-framework','Foundation',
                            '-framework','CoreGraphics','-o',str(exe)],check=True,timeout=90)
            result = subprocess.run([str(exe)],capture_output=True,text=True,check=True,timeout=30)
            self.assertIn('speed preset checks passed', result.stdout)
