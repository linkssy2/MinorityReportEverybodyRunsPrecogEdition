"""Pin original confirmation, audio and carousel mouse handoff contracts."""
import hashlib
import struct
from check_initializer_seeds import read, cfg

hooks = {h['at']: h for h in cfg['hook']}
assert hooks[0x1bff68]['call'] == 'MinorityDialogPointer'
assert hooks[0x1bf403]['call'] == 'MinorityPanelPointer'
assert hooks[0x1bf400]['call'] == 'MinorityStorageSelect'
assert hooks[0x1c0c68]['call'] == 'MinorityMenuPromptIcon'
assert hooks[0x1c0c68]['on_true'] == 0x1c0c8e
for begin, end, digest in [
    (0x1ba1c1, 0x1ba1e0, '9d24014f91a2499058efad51a1071da905d13f1852e32933961adf4774d85d36'),
    (0x1ba34c, 0x1ba36b, 'ace36cb40cd5deef6ba409416b174f05faf76d0f17f058665f58dfbbbb3e302a'),
    (0x1ba629, 0x1ba653, '0f28838923bf982ed641dd01659ddbcbf9e4ccf96223cc3c173caffe11a82b6f'),
    (0x1b739d, 0x1b73bb, 'fe80464dac81fb95559ad994368ef2793d3ee36cd95e2d2874eec8ca6d10a346'),
    (0x1b0710, 0x1b08b8, '167f872424f5c3bce45cafceb951ddac9cb3092ab6432e3b37bc92e1d40878c8'),
    (0x1b54d6, 0x1b5516, '776a02b0b594bf6592ac1d041f322c4cc74170c40d0ba3d6ec91e3f71fb54667'),
    (0x1b0a10, 0x1b0b55, '2dab7ce10222e294f5d9a43ea051bf3c2a933d6680df68d735e6f42bcb8809f1'),
    (0x1b4f20, 0x1b4f9c, '5276d1a223b398cfaf5a22ca23eb99bbf422fe620c5004fca581e0e5b8a0ea9b'),
    (0x1b8670, 0x1b87ab, '3dd6275f525dccd5ef890feb2ac200c5488a86e1dd2ad41ff82b1caa51092cd3'),
    (0x1b9b34, 0x1b9c72, '0e86a76fb0d0577d2e94e2b34ffeaf5d5b5009a7c23e48e6a3c2b7f107e6ebee'),
    (0x1b7f37, 0x1b7f55, '83d60da4318f381120d0fb1f197cfd017445ca4dfd2e3d1345a600e0426709f7'),
    (0x1b7fd8, 0x1b7ff6, 'c9b7f9570ca620a1ae40343fdc8e2c2c2ef5d0a521964b5a8dca457be30ad7f4'),
    (0x1b80fd, 0x1b811b, '9a820a6895f320fd4fecb1afbb00a5883d556e02dc560c9f28aada3e04128794'),
    (0x1b275d, 0x1b27cb, '7604292564586051d8a1768df7673c2044bc3f6c1724ad69ec1ec55126b57c5a'),
    (0x1bcfe2, 0x1bd039, '0d31be4981667e750abdc2ef9ccf422556c21da0c0dc83b2c6be17c596f989dd'),
    (0x1b5283, 0x1b52e3, "2fb28597b4ad9fb670e15166bc3d69e7cae42679553860961cbdada5c461b8ed"),
    (0x1b08d0, 0x1b0a10, "62326eb3879fb466499814ad037b9bf4f7e19a0fa4a55847fb9b7a44849d6e83"),
    (0x1bd039, 0x1bd363, "049818d62ad3442df72f8f1ca0ae0cc5fe668f0a11c389d304b2e26802c94b8f"),
    (0x1bff40, 0x1bff7d, "5085d96d97df7ab15ea67255c24c6f91511056762ac6fe2343d985845d3db5ea"),
    (0x1bf3f3, 0x1bf413, "71d60106f8fa8ca260f6ea1e457e6117d560a4a4861b85016e31d322e7c74287"),
    (0x1bf8d8, 0x1bf900, "331c485fa3471bff43b3f7fe5b435189d79684d08c341567036fa5e279d7ad6a"),
    (0x1d0650, 0x1d06c0, "431b18db82aa61e03e28b385880ba4610ac5a4a39a363aabdddb6762f94eaa6e"),
    (0x1d07dd, 0x1d08a1, "46a126cfac8249bfe354a46bec024933bda6ce28fc6838d061583abaf199ed2f"),
    (0x1cdef0, 0x1cdf70, "8820e7ffaac88e82ac16d42157aa11a5082fbb0d7921cef4374dafaba6ca993c"),
    (0x1d05b0, 0x1d0650, "950fd3955c7a9c77864986c5438ae423771156b34d087f15438c8d59e4752123"),
    (0x1b6de0, 0x1b6efb, "552483316e83eec7328270e3830720992568af1fd889f25019d158969a94df2d"),
    (0x1b5516, 0x1b5602, "09a8234f145ea6146d36fa4f00fb601096b52a043f1230e01f9ff1b121309ac1"),
    (0x1abaa0, 0x1abbbf, "c8de95b78f8eea8fa88d21a11ae80a72ad14d56cdac276a9b0100297e07f884d"),
    (0x1ac87f, 0x1ac942, "3ed8e7988a941e2ac5f1352294bb0b9fa5003b5f423d7bbe33dade262beb358a"),
    (0x1b6f90, 0x1b6fbf, "1ca9f2a96d072bcf25d323ac3e659aabe7fe451a1af9c53035c7acf457685a2b"),
    (0x1bf6ba, 0x1bf859, "6c8ed6a3112944839b42238e8d0a753adcd9038d2a3c0e76bbeec5d657c11443"),
    (0x1be690, 0x1be6f3, "3ac7cef9bda963dbd0d07dec50af0d2964916f04d6faa4008c29807f697a6c8c"),
    (0x1beae6, 0x1beb60, "424f764e4bfa022a65f45748bdab4618802f1f3c00daf42a30ac5431973f4532"),
    (0x1bebab, 0x1bed26, "96f6b5d9cf0c46ae1b71a4ba6dc5224fb93d744464ad03f35f50fe8d1c1cd949"),
    (0x1abbc0, 0x1abc82, "eb7024ccc85fc1ba44680002f5e9646a2d227470b195a9d3876c857fda7369a8"),
    (0x1d01f0, 0x1d0238, "2e90ef053cf10fb7f716486d222e0130caa639f44264c4a75053aadefe6f88cf"),
    (0x1c0c60, 0x1c0ca0, "75784bc713e64321287905072f978482cf04e41d10296692f9180ce1a0fd92f1"),
    (0x1c0bb0, 0x1c0c60, "6195a58abfed54999d9c129f9e9cc61d2aad4e3a80ac15f30b583bbc53087b67"),
    (0x1bb027, 0x1bb0d9, "590e12521ec22250d74a1b6b6121bdd504473dd055f7e66129cec6bf54bd13e9"),
    (0x1b6980, 0x1b69d0, "f5f34c03f04c4a09a9775cb4b59da5affc0d06997cb26afdd16caf708211e813"),
    (0x1b6b31, 0x1b6c25, "ec82630e689a8743741fef3d0356981fc949dd0e5d3deb5285d3150040a5b4bb"),
    (0x1bd457, 0x1bd5fe, "fd9defc13a36ae4e56ab660bc21d47266d3b9599789dacf037cc0560d87ab109"),
    (0x1bd68d, 0x1bd704, "62219dd308e6f35cd2a900555a694f6bab6b8115aaab3c91e91f37ae3c3c9725"),
    (0x1bca60, 0x1bce64, "d9a2dd61b5918d35d052c306ada2ad39e8540f96d31b518e5fc220799b56b63a"),
    (0x1b5f51, 0x1b60c6, "224b6510889866e22293256f2bfa26decd9463ffb6c3bbe245dc9c653db61ffc"),
    (0x1b9815, 0x1b9836, "2c6756c59313e3b5bffbdbc273780ad065360a733b6a69ab500f0fbf3ea9a2cb"),
    (0x1ba832, 0x1ba84e, "a5c5b41b5094eaa4d07b1c8e58c2a7ad237bbf02b3f4b20c4e3a7f2ee48a3643"),
    (0x1c1c20, 0x1c1c82, "f72735b28bbffaacf2ca0296f941645f027989a480a3e8770e98e0270cb79f48"),
    (0x1bd363, 0x1bd375, "e63e9a10b8217434fde02b24a1811cc7d689f7393925e400054df4524ceb8fe5"),
    (0x1b1d35, 0x1b1f92, "536c9935eed716a6764b960b5a9772eaa62227ac96225fb72a6afff1c07e4f87"),
]:
    assert hashlib.sha256(read(begin, end-begin)).hexdigest() == digest, hex(begin)
assert read(0x1bff68, 6).hex() == '50e852070100'
assert read(0x1bf403, 10).hex() == '83f8090f879d040000ff'
table = struct.unpack('<10I', read(0x1bf8d8, 40))
assert table[6-2] == 0x1bf85c and table[7-2] == 0x1bf87d
assert table[8-2] == 0x1bf6ba and table[10-2] == 0x1bf783
assert read(0x2b8258, 38) == b'ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890_\0'
for panel in (0x23, 0x26):  # Cheat entry and save naming share the original keyboard handler.
    index = read(0x1beed4 + panel - 0xe, 1)[0]
    assert struct.unpack('<I', read(0x1bee80 + index * 4, 4))[0] == 0x1bd363
assert read(0x1b7c96,14).hex() == 'c7461c01000000c7461805000000'
for panel in range(0x34,0x38):
    index = read(0x1beed4 + panel - 0xe, 1)[0]
    assert struct.unpack('<I', read(0x1bee80 + index * 4, 4))[0] == 0x1bcfe2
    index = read(0x1b2f0c + panel - 0xe, 1)[0]
    assert struct.unpack('<I', read(0x1b2ec4 + index * 4, 4))[0] == 0x1b275d
print('PASS: exact original dialog/helper/choice, panel action handoff, audio and carousel callbacks, save-name widget/character/delete/Done dispatcher, footer and prompt queue contracts; storage hook retained.')
