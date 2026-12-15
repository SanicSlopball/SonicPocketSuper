#!/usr/bin/env python3
import importlib.util
import sys
from pathlib import Path

script = Path(sys.argv[1]).resolve()
asm = Path(sys.argv[2]).resolve()
spec = importlib.util.spec_from_file_location('extract_collision_profiles', script)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
data = module.extract(asm)
assert data['profile_count'] == len(data['profiles']) == 56
assert data['mask_width'] == 8 and data['mask_height'] == 8 and data['mask_bytes'] == 64
assert data['profiles'][0]['id'] == 0
assert data['profiles'][0]['x_offset'] == 64
assert data['profiles'][0]['y_offset'] == 64
for profile in data['profiles']:
    assert len(profile['mask_a']) == len(profile['mask_b']) == 64
    assert all(0 <= x <= 255 for x in profile['mask_a'] + profile['mask_b'])
    assert -128 <= profile['x_offset'] <= 127
    assert -128 <= profile['y_offset'] <= 127
# The flat sentinel profile must preserve the original 0x7f values.
assert data['profiles'][0]['mask_a'] == [0x7f] * 64
assert data['profiles'][2]['mask_b'][0:10] == [1,1,1,1,1,1,1,1,2,2]
# Validate a byte beyond the previously truncated ten-byte prefix.
assert len(data['profiles'][4]['mask_a']) == 64
print(f"validated {len(data['profiles'])} collision profiles with complete 64-byte masks")
