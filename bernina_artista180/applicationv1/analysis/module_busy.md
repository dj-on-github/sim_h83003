# module_busy, arm by arm, both builds

V2 H'2443FA, V1 H'23406A, 63% aligned. Twelve states through a jump table on
H'110CC2, each its own list of "not yet". It is read here because it is what
proved H'11A349 and H'104078 absent rather than untranslated -- module_busy
exists in both builds, and where V2 reads a step counter V1 reads nothing --
and once the arms were lined up the rest of the table came with it.

The jump tables, for anyone going back in:

    state   00     01     02     03     04     05     06     07     08     09     0A     0B
    V2    244450 244460 24449A 2444C8 2444F6 244578 2445A0 2445CC 244630 244670 2446A6 2446C2
    V1    2340C0 2340D0 23410A 234138 234166 2341E8 234210 234232 234280 234298 2342B0 2342BE

Every absolute byte each arm READS, in order (writes are not in this table):

    02,03  V2  114D0E  114D71  114D45  114D3C
           V1  110C8E  110CDB  110CBB  110CB2
    04     V2  114D0E 114D55 114D54 114D30 114D0D 114D71 FFFEC6 114D0E 11F09C 11F0B4 ...
           V1  110C8E 110CCB 110CCA 110CA8 110C8D 110CBA FFFEC6 110C8E 11EEC0 11EED8 ...
    05     V2  114D0E  114D55  114D54  114D71
           V1  110C8E  110CCB  110CCA  110CBA
    06     V2  114D0E  114D54  114D71  114D3D
           V1  110C8E  110CCA  110CB3
    07     V2  114D0E  114D30  104074  114D71  then module_link_quiet twice
           V1  110C8E  110CA8                  then module_link_quiet twice
    08     V2  114D0E  114D71  104078  11A349  114D30  11A346 (word)
           V1  110C8E  110CBA
    09     V2  114D0E  104078  114D30  11A349  114D71
           V1  110C8E  110CBA
    0A     V2  114D0E  114D5D  then module_switches_show
           V1  110C8E

## What the table settles

**H'114D71 -> H'110CBA.** Four independent positions say so: states 04, 05,
08 and 09, each with a confirmed pairing on either side of it. H'114D71 is
the third worst stale address in the tree, 27 places in the C and V1 refs 0,
so this is worth having.

It is NOT a blanket rename, which is why it has not been applied as one. At
states 02 and 03 V1 reads H'110CDB in that position, not H'110CBA. V2 reads
one byte in all six arms and V1 does not, so V1's module_busy is not a
translation of V2's here -- it is different code that happens to ask a
similar question. Every one of the 27 places needs its own site read.

The rest of the pairings the table confirms, all of them already in the C:

    114D0E -> 110C8E    114D55 -> 110CCB    114D54 -> 110CCA
    114D30 -> 110CA8    114D0D -> 110C8D    114D45 -> 110CBB
    114D3C -> 110CB2    114D3D -> 110CB3    11F09C -> 11EEC0
    11F0B4 -> 11EED8

## What is left to do here, state by state

States 08 and 09 are done: V1 asks two things and the same two, so the C now
has one arm for both. The four of V2's six it dropped were the step
machines' -- H'104078, H'11A349, H'11A346 and H'114D30 -- so the C was
asking whether a machine V1 has not got had finished. Worth two cases.

Not done, and nothing will report most of it, because module_busy's 60 cases
reach only some of these arms:

  * **states 02, 03** -- the second test is H'110CDB, not H'114D71.
  * **state 06** -- V1 asks three things; the C asks four. Drop H'114D71.
  * **state 07** -- V1 asks H'110C8E bit 5, H'110CA8 and module_link_quiet,
    and nothing else. The C also asks H'0FFFF8 (V2's H'104074) and
    H'114D71, which is why `module_busy (state 07, 1040B4 = 01)` says busy
    where the original says free.
  * **state 0A** -- V1 asks one thing. V2 asks H'114D5D and, if it is set,
    calls module_switches_show and reports busy. V1 does neither, so the
    "piece of work of its own" the routine's comment describes is V2's. This
    is `module_busy (state 0A, the switches asked for)`, which fails on the
    original not touching the screen the rebuild draws to.

Those four are the whole of what the table says is still wrong here.
