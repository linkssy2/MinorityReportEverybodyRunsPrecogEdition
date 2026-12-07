"""Pin native Options extension, original call ABI and consumed-action route."""
import hashlib
import struct
from check_initializer_seeds import read, cfg

hooks = {h['at']: h for h in cfg['hook']}
assert hooks[0x1ba863]['call'] == 'MinorityOptionsBuild'
assert hooks[0x1bb8d0]['call'] == 'MinorityOptionsActivate'
assert hooks[0x1bb8d0]['on_true'] == 0x1bb907
assert hooks[0x1abfa0]['call'] == 'MinorityOptionsCover'
assert hooks[0x1abfa0]['on_true'] == 0x1abfab
assert hooks[0x1ac03a]['call'] == 'MinorityOptionsCover'
assert hooks[0x1ac03a]['on_true'] == 0x1ac05d
assert hooks[0x1ccbe0]['call'] == 'MinorityOptionsSelector'
assert hooks[0x1ccbe0]['on_true'] == 0x1ccbec
assert hooks[0x1bf0f9]['call'] == 'MinorityMenuPointer'
for begin, end, digest in [
    (0x1ba84e, 0x1ba86b, 'ea3b8d2699e089ca60f7ef2b3a44e7251b95b6b0e09081963877cf1d5951b6da'),
    (0x1bb8b5, 0x1bb8ed, 'dae52755a97990e52650d3976806d7ca09eeb792a5809d112e95c97ee2bcb6f5'),
    (0x1bb907, 0x1bb916, 'c21d011fc40920b22f79247a0814f7cdc326a9ec25c4445a9d0919f7b3994610'),
    (0x1bf229, 0x1bf26d, '3f27a2ec30e7bb63932cfa6ef4c34820e75278a6fe9f813862e52aa8e4bb3de0'),
    (0x1bf020, 0x1bf044, 'c866a180b15a7aa6be6bb299f0bc6010eec2355cab0eab3b6f02c50755a575c9'),
    (0xb0be0, 0xb0c61, 'f42149f3eb753b2a143244337a4587bb50a574ef3ac33079a9a897bb7d888ea0'),
    (0x1c1b40, 0x1c1c15, '6368d13ee14c21ffc1e5b81b42710a41adfe4d2d7fb5567c9f06a283f44bef90'),
    (0x1b9280, 0x1b94fc, 'ba49a6373391c2bc58cde92d4fda5806bcdb8453a44c46f70d8041775e761ab7'),
    (0x1b9cb0, 0x1b9dd2, 'a91be9a71693e0b34ca0cfa431ffb4ebe145ce134010dc9c82723ae1f3dcf878'),
    (0x1abf8e, 0x1ac063, '33c9eaa03637d2556bba9d88df385a0494e8383e55256f0d7badfe642e83be76'),
    (0x1b8d70, 0x1b8e34, '0edd2422a767d9bae92e369abdc2a464c8cd38460138c6a9207b997635d45842'),
    # Main root2 has six children3/8/D/F/12/1B before the seventh PC Quit action.
    (0x1b8e34, 0x1b8e89, 'd001e854d65f0b56e99e6fcbb226aed5a220b1455143cac174169ee47f74ca13'),
    (0x1b8f9c, 0x1b8ff1, '5b97a6dbbfeccacf9a7b2aeaabce9d7721baa5fa32ed4ff2e6c6f59eb8d764c3'),
    (0x1b9104, 0x1b9159, '4a15f5e1cd06807c00e84a7321617af6de26b54c7f1ad632df96cd5a506d1ca5'),
    (0x1b919c, 0x1b91f1, '5d0e761b2b9398170c7770080f2d1bf9da26bb33ac37e7bf9d0dc0865ec96927'),
    (0x1b9277, 0x1b92cc, '64b7195634026064bd649d8d28d1dbed4924fa7699959e36c828f116bf11c702'),
    (0x1b94fc, 0x1b9551, '6050e506a80b3368387b8363976a0b703108e6141b98ccdc378e69a1f12c6ce0'),
    (0x1bb8ed, 0x1bb907, '168d792852cca7695aa0c330c16733669169cdf24c24e8978a9aecb9adb27000'),
    (0x1bb993, 0x1bb9a2, '8b323aa856d0e2413c0006aa54b34b9541f6646ae4509542c84c0641ee41a369'),
    # The unrelated 75-string table is indexed by bonus/movie modal ordinal,
    # not a normal Options action ID. Preserve both exact guards.
    (0x1b57ed, 0x1b5810, '37e90a209ecbcc862373b6ea65034dc617481fb7ae4c3b53a33553fc658769ff'),
    (0x1b5904, 0x1b591e, 'fcf0ee6a047821bd70f4a0442cc8aece20474712d01dac3edd99d2065ea871e9'),
    # Native seven-row widget layout, actual final bounds and viewport mapping.
    (0x1ac767, 0x1ac85e, '3de39be119cdbbd1d0833215b65e2d8f5003063eb6cd540414fceb9923ecd1ae'),
    (0x1b0e20, 0x1b10a5, '12df4bff635fc90c517e6d3874e7762e2f0456deee718f5a2d9c908cb4986678'),
    (0x1cfd49, 0x1cfde6, 'ff2128ddf73c4a4ed89f5695379f08b3ae6050e3e18c9d152d72f15a90a48e45'),
    (0x1cdd94, 0x1cddcf, '7adc97ad14e60ec539edfc26faebfe2ceef8a71ad7ba1fc26a330597c39d0d62'),
    (0x1cd3f0, 0x1cd438, '7fc62b56fed16023b9d05eb9e46a1b380480b323aa42815f6417c175b5639f6e'),
    (0x1cd440, 0x1cd46b, 'd2fadff79293c20e2900ee557b94378a5854ed3734f04c66314cfd2c89e43fce'),
    (0x1ac521, 0x1ac5a4, 'b2b91f6fe886e80e102967dadc1b5759b9f98e59d1a527d77184142e54c49d67'),
    (0x1ccbe0, 0x1ccbed, '2d706c349155259b141ed257e6d0cbf1c29a3e37232d3207b47d8cec37415b09'),
]:
    assert hashlib.sha256(read(begin, end - begin)).hexdigest() == digest, hex(begin)
for address, expected in {
    0x1ba863: '5f5e5d5b83c424c3',
    0x1bb8d0: '83fa46896c2414',
    0x1bb907: 'b8010000005f5e5d5b83c408c20400',
    0x1abfa0: '8b8edc0000008b01ff5008',
    0x1abfab: '8b7c241085ff',
    0x1ac03a: '8b8ef40a00008a410484c075118b8e3c0500008b11ff52088b8efc0400008b01ff5008',
    0x1ac05d: '5f5e5bc20800',
    0x1c4e3b: 'a1c4f82e00506a018bcee8265affff',
    0x1b9abf: '8b8e6805000083c40c6a31e8b17f0000',
    0x1bf0f9: '8d48fc83f9070f87a4070000',
    0x1e0f70: 'b880020000c3',
    0x1e0f80: 'b8e0010000c3',
    0x9cfe8: 'e803041300',
    # Pause Options already has its own localized Cheats leaf3A. Reuse its
    # selection destination instead of appending a second Cheats action72.
    0x1b9d35: '68948c2b005152e81f2eefff83c40c6a3a8bcfe8d37e0000',
    0x1c1c6a: 'c70020f7280089582c8958308958348948108bf0',
    0x1b96eb: '6a218bcfe88c830000',
}.items():
    expected = bytes.fromhex(expected)
    assert read(address, len(expected)) == expected, hex(address)
assert struct.unpack('<I', read(0x1bf8b8 + (6 - 4) * 4, 4))[0] == 0x1bf229
assert struct.unpack('<I', read(0x1bc60c + read(0x1bc680, 1)[0] * 4, 4))[0] == 0x1bb8ed
assert struct.unpack('<I', read(0x1bf8b8 + (7 - 4) * 4, 4))[0] == 0x1bf2e4
assert struct.unpack('<I', read(0x1bf084, 4))[0] == 0x1bf033
assert struct.unpack('<I', read(0x28f940 + 24, 4))[0] == 0x1cdd30
assert struct.unpack('<I', read(0x28f900 + 24, 4))[0] == 0x1cd440
assert struct.unpack('<I', read(0x28f8c8 + 8, 4))[0] == 0x1ccbe0
assert struct.unpack('<I', read(0x28f8c8 + 24, 4))[0] == 0x1cd5f0
for address in (0x2b8a20, 0x2b8a28, 0x2b8c84, 0x2b8c8c):
    assert read(address, 8) == b'OPTIONS\0'
assert read(0x2b8c94, 7) == b'CHEATS\0'
assert read(0x2b8adc, 7) == b'CHEATS\0'  # Unchanged main Special > native Cheats.
case = read(0x1bc680 + 0x3a - 2, 1)[0]
assert struct.unpack('<I', read(0x1bc60c + 4 * case, 4))[0] == 0x1bbb22
print('PASS: native main/pause Options construction, original string/action ABI, selection handoff/consumed epilogue, backdrop/content boundary and modal-table exclusion')
