# The xystitch protocol

Version 2, in the V5.03 application and later. `pause` and `resume` came with
V5.05, `seek` and `where` with V5.06, `stitches` with V5.08. V5.02 has version 1; section 9 describes the differences, and how one
sender can serve both.

The xystitch protocol lets a computer on the machine's PC port sew a design on
a Bernina artista 180 stitch by stitch. The computer sends blocks of commands.
The machine acknowledges each block when it has received it, and says again when
it has carried it out.

It does not sew a block as it arrives. It collects a whole thread first, up to
the next `stop` or `finish`, and then sews it without a pause. So send blocks
ahead, as long as the machine says that it has room (section 6).

This document is for whoever writes the sending end. The machine's end is
[app_xystitch.c](app_xystitch.c), and
[bernina180sendpattern](../bernina180sendpattern) is a complete sender in
Python to compare against.

All numbers of more than one byte are sent high byte first. H' marks
hexadecimal.

## 1. The line

| | |
|---|---|
| Port | the machine's PC port, the one used for downloads |
| Rate | 19200 baud, unless the old protocol has changed it |
| Format | 8 data bits, no parity, 1 stop bit, no flow control |

The port is shared with the machine's old protocol, the one that echoes every
character (`R`, `N`, `PB`, `TrME` and so on).

- Outside a session, the old protocol works as it always has.
- A `start` block opens a session. From its first byte, the port belongs to
  xystitch: there is no echo, and the old protocol does not answer.
- The session ends at `finish`, or when the machine aborts. The old protocol is
  then back.

Send `start` only when the old protocol is idle, not part way through one of
its commands. Firmware before V5.02 answers `start` with a `Q` for each byte
(or other single characters) and never with a valid reply.

## 2. Blocks, from the computer

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | **count**: how many commands the block holds |
| 1 | 1 | **length**: the whole block in bytes, including count, length and CRC |
| 2 | length − 4 | the commands, one after another with nothing between |
| length − 2 | 2 | **CRC**, high byte first |

- The longest block is 255 bytes, which leaves 251 for commands. That is 41
  stitches, each a `movexy` and a `stitch`, or up to 255 packed in a
  `stitches`, some 230 in most designs.
- The CRC covers every byte before it, count and length included. It is
  CRC-16/CCITT-FALSE: polynomial H'1021, starting value H'FFFF, not reflected,
  not inverted. The CRC of the nine ASCII characters `123456789` is H'29B1.
- Send a block without pauses. If more than 30 ms pass between two bytes, the
  machine takes the block as cut short and answers with a nack.

### The enquiry

A block with a count of 0 and no commands, `00 04 5D 8B`, asks "where have you
got to?". The machine answers with a received-ack if anything it has accepted is
still to be carried out, and with a completed-ack if nothing is. Either one has
the numbers described in section 4. It changes nothing and can be sent at any
time in a session. Outside a session it is not answered.

Use it when an answer is overdue. **Never resend a block until you know it was
not received**, because the machine would sew it twice.

## 3. Commands

The low four bits of a command byte are the number of parameter bytes that
follow it. `stitches` has its packed data after that as well.

| Command | Byte | Parameters |
|---|---|---|
| `start` | H'10 | none |
| `stitch` | H'20 | none |
| `movexy` | H'34 | x, y: two signed 16-bit numbers |
| `setspeed` | H'41 | percent: 0 to 100 |
| `stop` | H'52 | colour: 1 to total; total: 1 to 99 |
| `finish` | H'60 | none |
| `halt` | H'70 | none |
| `pause` | H'80 | none |
| `resume` | H'90 | none |
| `seek` | H'A4 | x, y: two signed 16-bit numbers |
| `where` | H'B0 | none |
| `stitches` | H'C1 | count: 1 to 255; then the packed stitches, to the end of the block |

### start (H'10)

Opens a session. Must be the only command in its block.

The machine checks that it is ready, switches to the embroidery panel (screen
H'23, which from V5.11 says "Under external control via the xystitch protocol"
until the session ends), sends the hoop to its home position, measures which hoop is fitted, and
moves the hoop to its centre. This takes several seconds. If something is not
right, it sends an abort status instead (section 5).

After `start`, the position is 0,0, the speed is 50%, and block numbers begin
again from 0. `start` inside an idle session begins a new one.

### stitch (H'20)

One stitch at the current position: the needle goes down and comes up once.
A `stitch` with no `movexy` before it sews again in the same place.

### movexy (H'34)

Moves the hoop so that the needle is over x,y.

- Units are 0.1 mm.
- 0,0 is the middle of the hoop.
- x grows to the right and y grows away from the person sewing, so EXP
  coordinates can be used as they are. PES has y the other way up.
- Positions are absolute. Rounding errors cannot build up.
- Both must be inside the hoop: from −width/2 to +width/2 and from −height/2 to
  +height/2, with the sizes given by the reply to `start`.

How the move is made depends on what follows it:

| What is sent | What the machine does |
|---|---|
| `movexy` then `stitch`, within 12.0 mm in x and in y of the last stitch | sews it without stopping |
| `movexy` then `stitch`, further than that | sews slowly up to it, and waits with the needle up if the hoop needs longer |
| `movexy` not followed by `stitch` | stops with the needle up and moves |

The thread is not cut on a long move.

### setspeed (H'41)

The sewing speed, as a percentage of the foot control's range. 0 is the slowest
speed the motor turns at, not a stop. It takes effect from the next stitch and
lasts until it is changed.

It is an upper limit. The machine's own speed setting still applies, and long
stitches are sewn slower so that the hoop has stopped before the needle enters
the cloth.

From V5.07 the machine has two guard times of its own, set in its settings
block rather than by the protocol: milliseconds more to wait after the needle
comes out of the cloth before the hoop moves, and after the hoop stops before
the needle goes back in. When they are set every stitch is sewn slower to make
room for them. They are at H'57FF96 and H'57FF97, 0 to 50 each; anything over
50, a blank byte included, counts as 0.

From V5.09 there are two limits as well. H'57FF98 is a cap on the sewing speed, 30
to 99 percent of what the shortest stitches get with the motor setting and
`setspeed` as they are. H'57FF99 is how far the hoop goes at full speed, 2 to 11 mm
along x or y; longer moves are made at half speed with the needle up, as those over
12 mm always are. Anything else counts as no cap and as 12 mm. The second counts for
stitches as they arrive, not for those the machine has already.

### stop (H'52)

Stops with the needle up, shows the colour number and the total in the colour
box of screen H'23, beeps, and waits for the person at the machine. They change
the thread and hold the reverse button down until it sews, and the block
continues. There is no time limit.

It has to be held, for a little over half a second, because the machine's motor
can only be started while somebody is pressing the reverse button or the foot
control. Once started it runs to the end of the thread. If the thread has not
all arrived when the button is pressed, sewing begins when it has, and the
button must still be down then; if it is not, the machine asks again with a
waiting status. So send a `stop` before the first stitch, and send blocks
promptly.

While the machine waits here it has room for the next thread. Send it: it is
loaded while the person is busy.

Sent straight after `start` with a colour of 1, it shows "1 of n" and lets the
person begin when they are ready.

### finish (H'60)

Ends the session. Must be the only command in its block. The machine goes back
to the embroidery menu, and the port goes back to the old protocol.

### halt (H'70)

Ends the session without sewing the rest. Must be the only command in its block.
It is accepted at any time, also when there is no room for another block. The
machine finishes the stitch it is making, stops with the needle up, and answers
with the abort status `Stopped by the computer` and no ack. Send it again if
that does not come. Outside a session the answer is `No session: send start
first`, which is as good.

### pause (H'80) and resume (H'90)

From V5.05. Each must be the only command in its block. Like `halt` they are
accepted at any time in a session, have no block number and get no ack: the
answer is a status (section 5). Either can be sent again when no answer comes,
and does no harm.

`pause` makes the machine stand still with the needle up and stay so. If it is
sewing, it finishes the stitch it is making, or at high speed the one after.
The answer is `pausing` at once, and `paused` when nothing moves any more. If it
was paused already, only `paused`. While it is paused it still takes blocks if
there is room, and answers enquiries. The presser foot can be raised, and `halt`
and "menu" end the session.

`resume` is answered with `resumed`. The machine then goes on from where it was:
in the middle of a thread it moves the hoop to the next stitch and asks for the
reverse button, because the motor cannot be started without it. If it was
waiting for something when it was paused, it says so again. If it was not paused,
nothing happens.

To find out whether a machine can pause, send `resume` after `start`. Firmware
before V5.05 answers with nack 3, and nothing in it changes.

### seek (H'A4) and where (H'B0)

From V5.06. With these a design can be sewn from another stitch than the next,
say after the thread broke. Each must be the only command in its block, and has
no block number and gets no ack.

`where` asks how many stitches have been sewn since `start`, or since the last
`seek`. The answer is the reply H'57. It is accepted at any time in a session
and changes nothing, so it is also the way to find out whether a machine has
these commands: older firmware answers with nack 3. The number is exact once
the machine is paused.

`seek` takes the hoop to a point, with the needle up. It is accepted only while
the machine is paused (after the status `paused`) or on its way for an earlier
`seek`; otherwise the answer is nack 7. x and y are as for `movexy`, and outside
the hoop the answer is nack 4.

- **It drops everything that was accepted and not sewn.** Those blocks count as
  finished, and a completed-ack says so if there were any.
- The answer is `moving` at once, and `paused` when the hoop stands there,
  usually after half a second. There is no room for a block until then.
- It can be sent again, also while the hoop is moving. Only the last point
  counts.
- If somebody has turned the handwheel and the needle is down, the answer to
  `moving` is followed by a waiting status, and the hoop moves once the needle
  is up.

After `resume` the machine sews whatever is sent next, as after `start`. The
sender works out what that is. The thread is not asked for, so send a `stop`
first if the next stitch is in another colour than the one on the machine. A
`setspeed` that was dropped has to be sent again. To start a design in the
middle, send `start`, `pause`, then `seek` to the stitch, and `resume`.

### stitches (H'C1)

From V5.08. Up to 255 stitches, packed. Must be the only command in its block.
It does what as many pairs of `movexy` and `stitch` would, in about a byte each
instead of six: a thread of 4,000 stitches is sent in 3 seconds and not 15. Such
a block has a number, is acknowledged and is refused like any other.

A stitch is sent as a **step**: how far x and then y are from where the needle
was before it, which is the last stitch, or the last `movexy` if there has been
one since, or 0,0 after `start`, or the point of the last `seek`. x and y are
packed each by itself, in turn, with three numbers kept for each:

| | At first |
|---|---|
| the last step | 0 |
| the step before that | 0 |
| **mean** | 64 |

Sewing goes to and fro, so a step is mostly like the one *two* before it. For
each step:

1. The difference d is the step less the step before the last.
2. It is folded into v, which is never negative: 2d if d is 0 or more, and
   −2d − 1 if it is less. So 0, −1, 1, −2, 2 are 0, 1, 2, 3, 4.
3. k is the number of binary digits in mean / 16, rounded down: 0 for 0, 1 for
   1, 2 for 2 and 3, 3 for 4 to 7, and so on.
4. The bits sent are v / 2^k, rounded down, as that many ones; then a nought;
   then the low k bits of v, the highest first. If there would be twelve ones or
   more, twelve ones are sent and then all of v in 16 bits, with no nought
   between.
5. mean becomes mean + v − mean / 8, with the last rounded down, and with 255 for
   v if v is more. The last step becomes the one before the last, and this one
   the last.

The bits fill each byte from the highest down. The end of the last byte is filled
with noughts, and there must be no byte more. A stitch is never divided between
two blocks.

**The three numbers go on from one `stitches` to the next.** They go back to what
they are at first with every other command that has a block number, `start`
included, and with a `seek`. A block that is refused leaves them as they were, so
it can be sent again as it is. Enquiries, `pause`, `resume` and `where` change
nothing.

If one of the stitches is outside the hoop the answer is nack 4, and if the data
does not end where the block does it is nack 5. None of the block is sewn then.

To find out whether a machine has it, send it after `start` with a count of 0.
From V5.08 the answer is nack 4, before that nack 3, and nothing changes.

Four stitches after `start`, at 10,0, 12,30, 22,1 and 24,31, are the block
`01 0F C1 04 D0 13 FF C0 0F 03 F8 80 00 34 D4`:

| Step | x: d, v, k | Bits | y: d, v, k | Bits |
|---|---|---|---|---|
| 10,0 | 10, 20, 3 | `110 100` | 0, 0, 3 | `0 000` |
| 2,30 | 2, 4, 3 | `0 100` | 30, 60, 2 | `111111111111 0000000000111100` |
| 10,−29 | 0, 0, 3 | `0 000` | −29, 57, 3 | `11111110 001` |
| 2,30 | 0, 0, 2 | `0 00` | 0, 0, 4 | `0 0000` |

A block takes the machine long enough to sew that `finished` moves only every
half a minute or so. To show how far it is, send `where` now and then.

## 4. Replies, from the machine

Replies have a frame like a block's:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | **code** |
| 1 | 1 | **length**: the whole reply in bytes, at most 68 |
| 2 | length − 4 | the body |
| length − 2 | 2 | **CRC**, as for blocks |

| Reply | Code | Body |
|---|---|---|
| received-ack | H'06 | block number, room, blocks carried out (below) |
| completed-ack | H'04 | the same; for `start`, something else (below) |
| nack | H'15 | reason, then the number of the last block accepted |
| status | H'53 | kind, then text |
| whereabouts | H'57 | the answer to `where`: how many stitches, 4 bytes |

Throw away any reply whose CRC is wrong, and send an enquiry.

### Block numbers

`start` is block 0. Every block accepted after it is one more, going from 255
back to 0. A block refused with a nack does not use a number, nor does an
enquiry. The number shows which block an ack belongs to, which matters after a
lost reply.

### The acks

| Offset in body | Size | Field |
|---|---|---|
| 0 | 1 | **number**: in a received-ack the last block accepted, in a completed-ack the last carried out |
| 1 | 1 | **room**: 1 if the machine will take another block now, 0 if not |
| 2 | 2 | **finished**: how many blocks after `start` have been carried out |

- One completed-ack can stand for several blocks. Go by **finished**, not by
  counting acks.
- While room is 0, send nothing but enquiries and the commands that have no block
  number: `halt`, `pause`, `resume`, `seek` and `where`. When there is room
  again the machine says so by itself, with one more received-ack for the last
  block or with a completed-ack.
- **finished** goes from 65535 back to 0, and is the same number in a
  received-ack and a completed-ack, so either can be used for showing progress.

### The completed-ack of start

| Offset in body | Size | Field |
|---|---|---|
| 0 | 1 | block number, 0 |
| 1 | 1 | hoop code: 1 small, 3 medium, 5 large, 7 mega |
| 2 | 2 | width of the sewing field, in 0.1 mm |
| 4 | 2 | height of the sewing field, in 0.1 mm |

There is room for a block after it. Check that the design fits before sending
any of it. The answer to an enquiry does not have the hoop.

### nack

The block was not accepted and **nothing in it was carried out**. Every command
is checked before the first is started.

| Reason | Meaning | What to do |
|---|---|---|
| 1 | line error, or the block was cut short | send it again |
| 2 | CRC mismatch | send it again |
| 3 | unknown command byte | fix the sender |
| 4 | parameter out of bounds | fix the sender or the design |
| 5 | the commands do not fill the block exactly | fix the sender |
| 6 | a command that has to be alone in its block was not: any but `stitch`, `movexy`, `setspeed` and `stop` | fix the sender |
| 7 | there is no room for it | wait for an ack that says there is. For a `start` just after a job was broken off: the machine is still tidying up, for at most 15 seconds, so send it again every half second. For a `seek`: the machine is not paused |

After a damaged block, the machine waits for 30 ms of silence before it
answers. Wait for the nack before sending again.

## 5. Status

The body is one byte for the kind, then up to 63 ASCII characters to show the
user. There is no terminating zero.

| Kind | Meaning |
|---|---|
| 0 | **waiting**: the machine needs something done and then carries on by itself |
| 1 | **aborted**: the session is over; show the text and stop sending |
| 2 | **pausing**: `pause` has been received |
| 3 | **paused**: the machine stands still until `resume` |
| 4 | **resumed**: `resume` has been received |
| 5 | **moving**: `seek` has been received; `paused` follows |

Show a waiting status and carry on: keep sending if there is room, and keep
waiting if there is not.

| Text | When |
|---|---|
| `Change the thread, then hold the reverse button until it sews` | at every `stop` |
| `Lower the foot, then hold the reverse button until it sews` | sewing is about to begin and the foot is up |
| `Switch off the bobbin winder, then hold the reverse button` | sewing is about to begin and the winder is on |
| `Hold the reverse button until it sews` | sewing is about to begin and nothing is pressed: the button was let go too soon, no `stop` was sent, or the thread did not go into one run (section 6) |
| `The motor stopped: hold the reverse button until it sews` | the motor did not start, although the button had been pressed, or did not go on after a long move |
| `Press the foot control and keep it down while it sews` | that has happened more than once |
| `Turn the handwheel: the needle must be at the top` | at a `seek`, with the needle down |

An abort can come at any time in a session, also between blocks. No
completed-ack follows it. What was not yet sewn is lost, and sending starts over
from `start`.

| Text | When |
|---|---|
| `The embroidery module is not attached` | at `start`, or it was removed |
| `No hoop is attached` | at `start` |
| `Raise the presser foot to start` | at `start`; the hoop cannot be homed with it down |
| `Turn the handwheel: the needle must be at the top` | at `start` |
| `Switch off the bobbin winder` | at `start` |
| `The machine is sewing` | at `start` |
| `The machine is showing a message: clear it` | at `start` |
| `The machine is busy` | at `start` |
| `The machine is in service mode` | at `start` |
| `No session: send start first` | another command was sent outside a session |
| `Stopped at the machine` | "menu" was pressed on the screen |
| `The presser foot was raised while sewing` | |
| `The embroidery module stopped answering` | |
| `The motor did not turn` | |
| `The needle did not stop at the top` | |
| `Stopped by the computer` | `halt` |

Show the text as it comes rather than matching it. Later versions may add to
this list.

## 6. A session

```
computer                                     machine

start                              ->
                                   <-        received 0
                                             (checks, screen H'23, homes the hoop)
                                   <-        completed 0, hoop 155.0 x 200.0 mm
stop 1 of 2                        ->
                                   <-        received 1, no room, 0 finished
                                   <-        status 0 "Change the thread, then ..."
                                   <-        received 1, room
setspeed 60, movexy, stitch, ...   ->
                                   <-        received 2, room
movexy, stitch, ...                ->
                                   <-        received 3, room
stop 2 of 2                        ->
                                   <-        received 4, no room, 0 finished
                                             (the reverse button is held; blocks 2 and 3 are sewn)
                                   <-        completed 1, no room, 1 finished
                                   <-        completed 2, no room, 2 finished
                                   <-        completed 3, no room, 3 finished
                                   <-        status 0 "Change the thread, then ..."
                                   <-        received 4, room
   ...
finish                             ->
                                   <-        received 9, no room
                                             (it sews what it has)
                                   <-        completed 9, 9 finished
```

When exactly `stop` counts as carried out, and how the completed-acks are
divided up, may vary. Go by the numbers.

One block is on its way at a time: send the next after the received-ack. But do
not wait for the completed-ack, or the machine, which is waiting for the rest of
the thread, will have nothing to sew.

### What is sewn without a pause

Everything between one `stop` and the next `stop` or `finish` is one run, and
the motor does not stop in it. There are two exceptions, and after each of them
the machine has to ask for the button again:

- **The store is full**, after about 15,000 stitches. What has come is sewn, and
  there is no room until then. A long move takes the place of a few stitches.
- **The computer sends nothing for 3 seconds** in the middle of a thread. What
  has come is sewn.

### The same as bytes

| | Bytes |
|---|---|
| `start` | `01 05 10 16 68` |
| received 0, no room | `06 08 00 00 00 00 81 DC` |
| completed 0, hoop code 7, 155.0 × 200.0 mm | `04 0A 00 07 06 0E 07 D0 C4 BB` |
| `stop` 1 of 2 | `01 07 52 01 02 C9 AD` |
| received 1, no room, 0 finished | `06 08 01 00 00 00 F7 68` |
| received 2, room, 1 finished | `06 08 02 01 00 01 4B A5` |
| completed 2, room, 2 finished | `04 08 02 01 00 02 F0 86` |
| `finish` | `01 05 60 68 FF` |
| `halt` | `01 05 70 7A CE` |
| `pause` | `01 05 80 95 D1` |
| `resume` | `01 05 90 87 E0` |
| `seek` to 12.5, −8.0 mm | `01 09 A4 00 7D FF B0 9C 52` |
| `where` | `01 05 B0 A3 82` |
| the answer: 1234 stitches | `57 08 00 00 04 D2 93 13` |
| `stitches`, none | `01 06 C1 00 65 B1` |
| enquiry | `00 04 5D 8B` |

## 7. Timing, and what to do when an answer does not come

| Wait for | Suggested limit | Then |
|---|---|---|
| the received-ack | 2 seconds | send an enquiry |
| room, or a completed-ack | no limit | send an enquiry every 5 seconds as a sign of life |

Either can take as long as the person at the machine does, so silence
alone is not a failure. Several enquiries in a row without an answer is: the
machine is off or the cable is out.

When the received-ack is missing and the enquiry is answered:

| The enquiry's answer | Meaning |
|---|---|
| a received-ack with the new block's number | the block arrived |
| a completed-ack with the new block's number | the block arrived and is finished |
| an ack with an earlier number | the block did not arrive: send it again |
| nothing | send the enquiry again |

One thing to look out for: the machine sends a completed-ack whenever it has
finished a block, and one of those, with its earlier number, can arrive just when
the answer to the enquiry is due. Wait another half second for a received-ack or
a later number before deciding that the block did not arrive.

`start` has no earlier block to compare with and is safe to send again. If it
had arrived, the answer is nack 7 with block number 0.

`finish` closes the session, so a lost answer to it cannot be asked for again:

- If the received-ack came and the completed-ack did not, the session has ended.
- If neither came, send `finish` again. `No session: send start first` means
  that the first one worked.

## 8. Stopping early

- **From the computer:** send `halt`.
- **At the machine:** press "menu" on the screen. While the machine is sewing,
  hold it for about half a second. Raising the presser foot while it is sewing
  also ends the session.
- **If the computer disappears:** the machine sews what it has and waits. A new `start` takes over, and "menu" ends the session.

The other boxes on screen H'23 do nothing during a session, and from V5.11 they
are not shown. The foot control
does not set the speed or stop the sewing. Where the machine asks for a press to
start sewing it serves as well as the reverse button, except at a `stop`.

## 9. Version 1, in V5.02

V5.02 carries out each block as it comes, and has no store for the next. It
differs in this:

| | V5.02 | From V5.03 |
|---|---|---|
| Body of an ack, except the completed-ack of `start` | block number only, 1 byte | 4 bytes |
| Blocks outstanding | one; the next gets nack 7 until the completed-ack | as many as there is room for |
| Between two blocks | the motor rests, and on a real machine has to be started with the button again | sews on |
| `halt` | nack 3 | ends the session |
| `pause`, `resume` | nack 3 | nack 3 before V5.05 |
| `seek`, `where` | nack 3 | nack 3 before V5.06 |
| `stitches` | nack 3 | nack 3 before V5.08 |
| To stop early | wait for the completed-ack, then `finish` | `halt` |

The received-ack of `start` tells them apart: its body has 1 byte or 4. A sender
for both treats a 1-byte received-ack as "no room" and a 1-byte completed-ack as
"room, and this block is finished", and is otherwise the same.

A sender made for V5.02 still works with later versions, but not well: it waits
for each block to be sewn, and the machine waits 3 seconds for more before it
sews it and then asks for the button.
