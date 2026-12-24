.logopen /t C:\PPTrace\PlayerPanel-AE1170.txt
.expr /s masm
lmvm SkyrimSE
lm m CharacterPanel
.echo ==== AE 32633 filter ====
u SkyrimSE+0x53C320 SkyrimSE+0x53C524
.echo ==== AE 32665 project lookup ====
u SkyrimSE+0x53D570 SkyrimSE+0x53D634
.echo ==== AE 32628 query wrapper ====
u SkyrimSE+0x53C080 SkyrimSE+0x53C0CF
.echo ==== AE 43625 resource lookup ====
u SkyrimSE+0x7C5B00 SkyrimSE+0x7C5DF3
.echo ==== AE 43645 event resolution ====
u SkyrimSE+0x7C66B0 SkyrimSE+0x7C6829
.echo ==== AE 32660 resource IDs ====
u SkyrimSE+0x53D190 SkyrimSE+0x53D33D
.echo ==== AE 13106 resource consumer ====
u SkyrimSE+0x193280 SkyrimSE+0x19345F
.echo ==== AE 63468 load queue ====
u SkyrimSE+0xBA8C00 SkyrimSE+0xBA8DC9
.echo ==== AE 32633 ext (5064 layer +0x53c525..+0x53c7ff) ====
u SkyrimSE+0x53C525 L0x2DB
.echo ==== AE 43625 tail probe (end+1..+0x300) ====
u SkyrimSE+0x7C5DF4 L0x300
.echo ==== AE callee 0xCE9C0 from 32633 filter ====
u SkyrimSE+0xCE9C0 L0x200
.echo ==== AE callee 0xBB6AA0 from 32633 filter ====
u SkyrimSE+0xBB6AA0 L0x200
.echo ==== AE callee 0xCC8460 from 32665 project lookup ====
u SkyrimSE+0xCC8460 L0x200
.echo ==== AE callee 0x14EF60 from 43625 resource lookup ====
u SkyrimSE+0x14EF60 L0x200
.echo ==== AE callee 0x1D1DE0 from 43625 resource lookup ====
u SkyrimSE+0x1D1DE0 L0x200
.echo ==== AE callee 0x6D88F0 from 43625 resource lookup ====
u SkyrimSE+0x6D88F0 L0x200
.echo ==== AE callee 0x6D8900 from 43625 resource lookup ====
u SkyrimSE+0x6D8900 L0x200
.echo ==== AE callee 0x1EE360 from 43645 event resolution ====
u SkyrimSE+0x1EE360 L0x200
.echo ==== AE callee 0x65CD10 from 43645 event resolution ====
u SkyrimSE+0x65CD10 L0x200
.echo ==== AE callee 0x179710 from 13106 resource consumer ====
u SkyrimSE+0x179710 L0x200
.echo ==== AE callee 0xBA8B30 from 13106 resource consumer ====
u SkyrimSE+0xBA8B30 L0x200
.echo ==== AE callee 0xBAAA40 from 63468 load queue ====
u SkyrimSE+0xBAAA40 L0x200
.echo ==== AE callee 0xBAB670 from 63468 load queue ====
u SkyrimSE+0xBAB670 L0x200
.echo ==== PP_CAPTURE_END ====
.logclose
qd
