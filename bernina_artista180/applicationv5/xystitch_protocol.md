# The xystitch protocol

Version 1, in the V5.02 application and later.

The xystitch protocol lets a computer on the machine's PC port sew a design on
a Bernina artista 180 stitch by stitch. The computer sends blocks of commands.
The machine acknowledges each block twice: once when it has received it, and
again when it has carried it out.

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
  stitches, each a `movexy` and a `stitch`.
- The CRC covers every byte before it, count and length included. It is
  CRC-16/CCITT-FALSE: polynomial H'1021, starting value H'FFFF, not reflected,
  not inverted. The CRC of the nine ASCII characters `123456789` is H'29B1.
- Send a block without pauses. If more than 30 ms pass between two bytes, the
  machine takes the block as cut short and answers with a nack.

### The enquiry

A block with a count of 0 and no commands, `00 04 5D 8B`, asks "where have you
got to?". The machine answers with the received-ack of the last block if it is
still being carried out, or its completed-ack if it is finished. It changes
nothing and can be sent at any time in a session. Outside a session it is not
answered.

Use it when an answer is overdue. **Never resend a block until you know it was
not received**, because the machine would sew it twice.

## 3. Commands

The low four bits of a command byte are the number of parameter bytes that
follow it.

| Command | Byte | Parameters |
|---|---|---|
| `start` | H'10 | none |
| `stitch` | H'20 | none |
| `movexy` | H'34 | x, y: two signed 16-bit numbers |
| `setspeed` | H'41 | percent: 0 to 100 |
| `stop` | H'52 | colour: 1 to total; total: 1 to 99 |
| `finish` | H'60 | none |

### start (H'10)

Opens a session. Must be the only command in its block.

The machine checks that it is ready, switches to the embroidery panel (screen
H'23), sends the hoop to its home position, measures which hoop is fitted, and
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
| `movexy` then `stitch`, further than that | stops with the needle up, moves, starts again |
| `movexy` not followed by `stitch` | stops with the needle up and moves |

The thread is not cut on a long move.

### setspeed (H'41)

The sewing speed, as a percentage of the foot control's range. 0 is the slowest
speed the motor turns at, not a stop. It takes effect from the next stitch and
lasts until it is changed.

It is an upper limit. The machine's own speed setting still applies, and long
stitches are sewn slower so that the hoop has stopped before the needle enters
the cloth.

### stop (H'52)

Stops with the needle up, shows the colour number and the total in the colour
box of screen H'23, beeps, and waits for the person at the machine. They change
the thread and hold the reverse button down until it sews, and the block
continues. There is no time limit.

It has to be held, for a little over half a second, because the machine starts
its motor only while the button is down. That press is also what lets the motor run. The machine's motor can only be
started by somebody pressing the reverse button or the foot control, and the
permission lasts for the colour: until the next `stop`, until the presser foot
is raised, or until the machine has waited five seconds for the next block.
After that the machine asks for another press with a waiting status. So send a
`stop` before the first stitch, and send blocks promptly.

Sent straight after `start` with a colour of 1, it shows "1 of n" and lets the
person begin when they are ready.

### finish (H'60)

Ends the session. Must be the only command in its block. The machine goes back
to the embroidery menu, and the port goes back to the old protocol.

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
| received-ack | H'06 | block number |
| completed-ack | H'04 | block number; for `start`, five more bytes (below) |
| nack | H'15 | reason, then the number of the last block accepted |
| status | H'53 | kind, then text |

Throw away any reply whose CRC is wrong, and send an enquiry.

### Block numbers

`start` is block 0. Every block accepted after it is one more, going from 255
back to 0. A block refused with a nack does not use a number, nor does an
enquiry. The number shows which block an ack belongs to, which matters after a
lost reply.

### The completed-ack of start

| Offset in body | Size | Field |
|---|---|---|
| 0 | 1 | block number, 0 |
| 1 | 1 | hoop code: 1 small, 3 medium, 5 large, 7 mega |
| 2 | 2 | width of the sewing field, in 0.1 mm |
| 4 | 2 | height of the sewing field, in 0.1 mm |

Check that the design fits before sending any of it. The answer to an enquiry
has only the block number.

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
| 6 | `start` or `finish` was not alone in its block | fix the sender |
| 7 | the last block is still being carried out | wait for its completed-ack. For a `start` just after a job was broken off: the machine is still tidying up, for at most 15 seconds, so send it again every half second |

After a damaged block, the machine waits for 30 ms of silence before it
answers. Wait for the nack before sending again.

## 5. Status

The body is one byte for the kind, then up to 63 ASCII characters to show the
user. There is no terminating zero.

| Kind | Meaning |
|---|---|
| 0 | **waiting**: the machine needs something done and then carries on by itself |
| 1 | **aborted**: the session is over; show the text and stop sending |

A waiting status comes between a block's received-ack and its completed-ack.
Show it and keep waiting.

| Text | When |
|---|---|
| `Change the thread, then hold the reverse button until it sews` | at every `stop` |
| `Lower the foot, then hold the reverse button until it sews` | sewing is about to begin and the foot is up |
| `Switch off the bobbin winder, then hold the reverse button` | sewing is about to begin and the winder is on |
| `Hold the reverse button until it sews` | sewing is about to begin and nothing is pressed: the button was let go too soon, no `stop` was sent, or the machine waited more than five seconds for this block |
| `The motor stopped: hold the reverse button until it sews` | the motor did not start, although the button had been pressed |
| `Press the foot control and keep it down while it sews` | that has happened more than once |

An abort can come at any time in a session, also between blocks. No
completed-ack follows it. The block being carried out is lost part way, and
sending starts over from `start`.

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
                                   <-        received 1
                                   <-        status 0 "Change the thread, then ..."
                                             (the reverse button is held)
                                   <-        completed 1
setspeed 60, movexy, stitch, ...   ->
                                   <-        received 2
                                   <-        status 0 "Lower the foot, then ..."
                                             (the foot is lowered, the button held; it sews)
                                   <-        completed 2
movexy, stitch, ...                ->
                                   <-        received 3
                                   <-        completed 3
stop 2 of 2                        ->
   ...
finish                             ->
                                   <-        received 9
                                   <-        completed 9
```

One block is outstanding at a time. The next is sent after the completed-ack,
so the machine pauses briefly with the needle up between blocks. Full blocks
keep those pauses as few as possible.

### The same as bytes

| | Bytes |
|---|---|
| `start` | `01 05 10 16 68` |
| received 0 | `06 05 00 81 C9` |
| completed 0, hoop code 7, 155.0 × 200.0 mm | `04 0A 00 07 06 0E 07 D0 C4 BB` |
| `stop` 1 of 2 | `01 07 52 01 02 C9 AD` |
| received 1 | `06 05 01 91 E8` |
| `finish` | `01 05 60 68 FF` |
| enquiry | `00 04 5D 8B` |

## 7. Timing, and what to do when an answer does not come

| Wait for | Suggested limit | Then |
|---|---|---|
| the received-ack | 2 seconds | send an enquiry |
| the completed-ack | no limit | send an enquiry every 5 seconds as a sign of life |

A completed-ack can take as long as the person at the machine does, so silence
alone is not a failure. Several enquiries in a row without an answer is: the
machine is off or the cable is out.

When the received-ack is missing and the enquiry is answered:

| The enquiry's answer | Meaning |
|---|---|
| received-ack with the new block's number | the block arrived and is being carried out |
| completed-ack with the new block's number | the block arrived and is finished |
| an ack with the number before it | the block did not arrive: send it again |
| nothing | send the enquiry again |

`start` has no earlier block to compare with and is safe to send again. If it
had arrived, the answer is nack 7 with block number 0.

`finish` closes the session, so a lost answer to it cannot be asked for again:

- If the received-ack came and the completed-ack did not, the session has ended.
- If neither came, send `finish` again. `No session: send start first` means
  that the first one worked.

## 8. Stopping early

- **From the computer:** stop sending, wait for the completed-ack of the block
  in progress, then send `finish`. A block cannot be interrupted from the
  computer.
- **At the machine:** press "menu" on the screen. While the machine is sewing,
  hold it for about half a second. Raising the presser foot while it is sewing
  also ends the session.
- **If the computer disappears:** the machine finishes the block it has and
  waits. A new `start` takes over, and "menu" ends the session.

The other boxes on screen H'23 do nothing during a session. The foot control
does not set the speed or stop the sewing. Where the machine asks for a press to
start sewing it serves as well as the reverse button, except at a `stop`.
