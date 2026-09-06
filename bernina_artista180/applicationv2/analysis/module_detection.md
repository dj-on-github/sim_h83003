# Finding the embroidery module — the same in both, and what is not

The question was whether the two builds detect the embroidery module
differently. They do not. Every routine that brings the link up, asks the
module to say who it is, and records the answer is the same code in both,
instruction for instruction once the data addresses are mapped across. What
differs is all downstream of that: what the machine does once it knows.


## The detection path

`module_link_wake` runs once and once only. A byte remembers that it has --
V3 `H'114DA2`, V2 `H'114D5C` -- and a machine that is already downloading,
which is bit 0 of `H'FFFEC4` up, is left alone. Otherwise it brings the SCI
up three times over with a `H'32` gap between, and sends message `H'04`
sub-code `H'06`.

The reply comes back through `isr_sci0_rxi` and lands in `rx_frame_done`,
whose case 9 raises bit 7 of the module flag byte -- V3 `H'114D51`, V2
`H'114D0F`. `rx_msg_09` raises bit 0 of the same byte when the sub-code is
not nought, which is what says *which* module answered.

`module_restart` is the one that latches it. It sends `H'04`/`H'06` again,
waits `H'FA`, and if bit 7 is up sets bits 0 and 5 of `H'FFFEC4` and puts the
module's status byte -- V3 `H'114D78`, V2 `H'114D36`, the one `module_key`
tests against `H'EE` -- to `H'03`.

`module_identify` is the slow confirmation: five bytes at the head of the
reply buffer against five in the machine's own identity block at `H'200103`
-- the same address in both -- tried up to `H'9C4` times with a delay
between. Both builds carry the same quirk in it, that the ROM's byte is sign
extended and the module's is not, so any expected byte of `H'80` or over
could never match. None of the five is.

The other end of it, `module_link_lost`, is the module having gone: the
buffers cleared, the link claimed, the machine marked unplugged, and the
screen put back to whichever of `H'13` and `H'14` matches what bit 0 said was
attached. If the hardware is still moving it waits a pass and asks again next
time. `module_kind_screen`, which is the screen those two settle on, is the
same code as well.

All of it is identical, and so is everything it leans on -- twenty routines
in all:

    sci0_module_init   module_link_wake   module_restart    module_identify
    module_ready       module_is_idle     rx_frame_done     rx_msg_09
    link_send_start    link_idle3         module_link_quiet link_claim
    module_talk_end    module_park        module_unpark     module_wait_pass
    module_give_up     config_block_check module_link_lost  module_kind_screen

`module_version_screen` looks like a twenty-first and is not: the only thing
in it that moved is the address of a ROM string, V3 `H'250ADF` against V2
`H'24E695`, which is a relocation and not a change.

`module_link_wake` is reached from the same nine places in both. The
configuration byte at `H'57FF80`, `H'AA` against `H'B4` for "no module", is
read at the same fourteen places, in the same shapes.


## What differs

Everything below is a difference in what is done with the answer, not in
getting it.

| | V3 | V2 |
| --- | --- | --- |
| `key_scan` | the start key is taken only if, when bit 0 says a module is fitted, `module_ready` agrees | reported whenever the key is down |
| `module_lost_home` | raises a homing-pending flag and calls `module_home_request` | raises the `H'20` request bit, stands the state machine down, and never asks it to home |
| `module_busy` case 4 | also busy while the state byte is below `H'0A` | that test is not there |
| `module_busy` case 9 | six tests, the sixth on the `H'11A63A` word | five |
| `module_state_machine` | the settle sub-machine turns back while the homing flag is up, and clears it | no such flag |
| the settle timeout | `H'7D` into `H'11F54D` | `H'46` into `H'11F338` |
| `module_key` | twelve codes through a reversed jump table; `H'74` sends a message and waits on the link | eight tested one after another, and nothing in it touches the link |
| `module_colour_run` | two guards ahead of the wait loop | none, so it waits for ever |

`module_busy` case 4 is worth a word. Screen four is the panel, so V3's extra
test holds the whole panel busy until the module's state byte has reached
`H'0A`. V2 does not have it and the panel is live sooner.


## The one structural difference

V3 has a flag V2's RAM layout has no room for: `H'114D94`, homing pending.
`module_lost_home` raises it and asks the module to home; the settle
sub-machine turns back while it is up and clears it on the way past;
`module_give_up` reads its companion `H'114D93` to decide whether to ask
again. That last byte does have a counterpart -- V2 `H'114D4F`, and
`module_give_up` is the same routine in both -- but the flag itself does not.

The map collapses V3 `H'114D94` onto V2 `H'114D20`, which is also where V3
`H'114D62`, the module state byte, lands. That is one of ten places where two
V3 addresses come down on one V2 address, so a diff that trusts the map
misreads those lines as tests of the state byte. They are not; they were
checked against the source.

`H'114D94` exists in V2, but it is the pedal hold counter, a word, and V3
keeps that at `H'114DDC`. The two layouts simply part company here.


## How much of this is checked

These are differences between two reconstructions, each compared against its
own ROM by its own case list, and both lists now pass in full --
applicationv2 6,731 of 6,731, application 6,813 of 6,813.

Six of application's failures used to land here, on `module_kind_screen`, and
finding out why is what closed the last of that build's 163. The identity
block at H'200100 carried "NMMV05.01" where the ROM has "NMMV03.01", so the
five bytes `module_identify` compares never matched, it spun out, and the
routine gave up with a claim of H'0B. The same string drove
`config_block_check` to reflash the settings block on every start-up, which
was the other 157.

Every routine named above carries cases in both specs, in equal numbers:

    module_busy 57   module_state_machine 50   key_scan 41
    module_ready 16   module_is_idle 8   module_talk_end 7
    module_kind_screen 14   module_restart 6   module_wait_pass 6
    module_link_wake 3   module_identify 3   link_claim 3
    module_park 2   sci0_module_init 1   module_unpark 1

`module_link_quiet`, `link_idle3`, `module_give_up`, `module_lost_home` and
`module_link_lost` have no case of their own; they are reached through the
fifty and the fifty-seven.

One caveat on the applicationv2 side. Its eight `module_kind_screen` "kind"
cases seed the module's reply at `H'104C90`, which is where the reply buffer
is in V3; here `module_reply_buffer` returns `H'104D00`, so the seed lands
nowhere, `module_identify` spins out and both sides take the same H'0B
bail-out. They pass, and four differently named cases report the same
4,655,196 steps and twelve bytes, which is what that looks like. Seeding
`H'104D00` with "V02.0" instead brings them down to about a thousand steps
and seventeen to thirty bytes, and all fourteen still pass -- so the arm is
right, it just was not being reached. Not applied.


## One thing not settled

`H'FFFEC4` is read as the pedal byte in `pedal_hold_service`, where bit 0 is
the pedal down, and written as the module-present latch in `module_restart`,
where bit 0 is the module being there. Both builds do both. The likeliest
reading is an input latch and an output latch sharing an address, which the
dump cannot confirm either way. It does not bear on the question -- the two
builds treat it alike -- but anything written about bit 0 should say which of
the two it means.
