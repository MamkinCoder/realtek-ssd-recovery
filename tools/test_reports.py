from pathlib import Path
import json
import unittest
import zlib
from profile_report import profile
from log_report import summarize
from mailbox_report import report, NAND_ID, OFFSETS

class Reports(unittest.TestCase):
    def test_paired(self):
        block = bytearray(4096)
        block[:8] = b'RTSANSSD'
        block[64:74] = b'PRIVATE123'
        block[0x764] = 16
        block[252:256] = (zlib.crc32(block[256:]) ^ 0xE71CB5E2).to_bytes(4, 'little')
        data = bytes(0x6A00) + b''.join(block[i:i+512]*2 for i in range(0,4096,512))
        result = profile(data)
        self.assertEqual(result['clock_mhz_in_this_case'], 533)
        self.assertTrue(result['matches_observed_windows_crc_relation'])
        self.assertNotIn('PRIVATE', json.dumps(result))
        with self.assertRaises(ValueError):
            profile(data[:-1]+b'x')
        with self.assertRaises(ValueError):
            profile(data[:-1])
        with self.assertRaises(ValueError):
            profile(bytes(4096))

    def test_markers(self):
        text = 'PRIVATE123 Step 17 -- Llf Init -> Fail -- ErrorCode: 0x1440\rDo LLF Flash fail(SET_FEATURE), 0xff02'
        result = summarize(text)
        self.assertEqual([r['code'] for r in result['events']], ['0x1440','0xFF02'])
        self.assertNotIn('PRIVATE',json.dumps(result))
        self.assertEqual(result['events'][0]['step'],17)
        self.assertNotIn('format', summarize('Clear DL Tag and setting in SPI\nPass')['counts'])

    def test_mailbox(self):
        data = bytearray(512)
        data[:4] = bytes.fromhex("00 64 04 00")
        for i in OFFSETS:
            data[i:i+8] = NAND_ID
        self.assertEqual(report(data)['matching_sbi5_slots'], 8)
        self.assertEqual(report(data)['freshness'], 'unknown')
        data[127] ^= 1
        self.assertFalse(report(data)['eight_equal_nonblank_slots'])
        self.assertFalse(report(bytes(512))['eight_equal_nonblank_slots'])
        with self.assertRaises(ValueError):
            report(data[:-1])

    def test_real_log(self):
        logs = Path(__file__).resolve().parents[1]/'logs'
        self.assertGreater(summarize((logs/'F-32-rx.txt').read_text())['counts']['feature'],0)
        self.assertNotIn('feature',summarize((logs/'F-66-rx.txt').read_text())['counts'])

if __name__ == '__main__':
    unittest.main()
