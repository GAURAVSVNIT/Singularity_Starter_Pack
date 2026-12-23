# Contract 2 v1.0: the exchange protocol

Status: draft for review by the validator. Rules marked **(clarified)** fill a gap
or settle a conflict in the build guide and need a mentor's confirmation.

## Rules

| Topic | Rule |
|---|---|
| Transport | TCP. UTF-8 without a byte-order mark, one JSON object per line, ending in `\n`. A line is at most 4,096 bytes, newline included. |
| Prices | Integers in paise: 100.25 is `10025`. Every price is a multiple of the session tick (1, 5 or 10 paise). |
| Integers | Written without a decimal point: `10`, not `10.0` or `"10"`. |
| Quantity | Positive integer, in units. |
| IDs | The sender picks `client_id`, unique on its connection since the last reset. The engine answers with `order_id`, an integer unique since the last reset. `cancel` uses `order_id`. |
| Order types | `limit` (default) or `market`. A market order fills against the book; any remainder is cancelled and never rests. |
| Matching | Price-time priority. A fill happens at the resting order's price. A participant may trade with itself. |
| Connections | The engine accepts at least 4 simultaneous connections on `--port`. |
| Timeouts | The engine answers each inbound message within 2 seconds of wall time. |
| Extra fields | Senders add no fields beyond those listed here. Receivers ignore fields they do not know. **(clarified)** |

### Message order

For each inbound message the engine writes, in this order:

1. the `ack` to the sender;
2. every `fill` it caused, in trade order; for each trade, the incoming order's
   fill first, then the resting order's **(clarified)**;
3. for a market order with a remainder, `cancelled` to the sender;
4. one `book_update` to every connected client.

It reads the next inbound message only after these writes. This is what makes a
simulated session repeatable, so an engine that breaks it cannot be tested.

### book_update

Sent after **every** inbound message, including rejected and malformed ones and
those that leave the book unchanged. `seq` goes up by 1 each time. It is sent at no
other time: not when a client connects, and not when one disconnects **(clarified)**.

`bids` and `asks` hold the top 5 price levels as `[price, total_qty]`, best price
first. `last_trade` is the price of the latest trade, or `null` if there has been
none since the last reset **(clarified)**.

### Reset and tick

`reset` clears the book, the order IDs, the used `client_id`s and `last_trade`, for
every connection. The answer is a `book_update` with `seq` 0 to every client and no
`ack`. The next `book_update` has `seq` 1. An engine may restart `order_id` from the
beginning or carry on counting **(clarified)**.

`reset` may carry `tick`, the tick size in paise for the session that follows. Without
it the engine keeps its current tick, which is 1 when it starts **(clarified: the
guide gives the engine no other way to learn the tick)**.

A TCP connection can look open to a client before the engine has accepted it, and a
`book_update` sent in between never reaches it. Event Horizon therefore opens its
connections one at a time, and on each one sends `reset` and waits for the answer
before opening the next **(clarified)**.

### Rejected orders and cancels

An invalid order or cancel gets an `ack` with `"status":"rejected"` and one reason. If
several apply, the engine gives the first in this list **(order clarified)**. The
engine never closes the connection over a bad order.

| For | Reason | When |
|---|---|---|
| new_order | `bad_side` | side missing, or not `buy` or `sell` |
| new_order | `bad_qty` | qty missing, not an integer, or below 1 |
| new_order | `bad_price` | limit order with price missing, not an integer, or 0 or less |
| new_order | `off_tick` | limit order with a price that is not a multiple of the tick |
| new_order | `duplicate_client_id` | client_id already used on this connection, by an accepted or a rejected order |
| cancel | `unknown_order` | the engine never issued this order_id since the last reset |
| cancel | `already_filled` | the order is fully filled |
| cancel | `already_cancelled` | the order was cancelled, by a cancel or as a market remainder |
| cancel | `not_owner` | the order belongs to another connection |
| either | `not_implemented` | starter servers only |

### Malformed lines

A malformed line gets `{"type":"error","reason":"malformed"}` to the sender, then a
`book_update` to everyone. The engine stays up. A line is malformed if it **(list clarified)**:

- is not one valid JSON object, or breaks the transport rule above;
- has a missing or unknown `type`, or one that participants do not send;
- is a `new_order` whose `client_id` is missing, or not a string of 1 to 32 characters;
- is a `new_order` whose `order_type` is neither `limit` nor `market`;
- is a `cancel` whose `order_id` is missing or not an integer;
- is a `reset` whose `tick` is not 1, 5 or 10.

### Disconnects

When a client disconnects, its resting orders stay in the book and can still trade,
until the next reset **(clarified)**. The engine stays up.

## Messages

Every message has a `type`. The JSON Schemas in [schemas/](schemas/) are the
exact definition of each one. Examples use a tick of 5 paise.

### Participant to engine

```json
{"type":"new_order","client_id":"b-17","side":"buy","price":10025,"qty":10}
{"type":"new_order","client_id":"b-18","side":"sell","qty":5,"order_type":"market"}
{"type":"cancel","order_id":5012}
{"type":"reset"}
{"type":"reset","tick":5}
```

| Field | Type | Rule |
|---|---|---|
| `client_id` | string, 1 to 32 characters | unique on its connection since the last reset |
| `side` | `buy` or `sell` | |
| `price` | integer, paise | required for limit orders, above 0, a multiple of the tick; ignored for market orders |
| `qty` | integer | at least 1 |
| `order_type` | `limit` or `market` | optional, default `limit` |
| `order_id` | integer | from an earlier `ack` |
| `tick` | 1, 5 or 10 | optional |

### Engine to participant

```json
{"type":"ack","for":"new_order","client_id":"b-17","order_id":5012,"status":"accepted"}
{"type":"ack","for":"new_order","client_id":"b-19","status":"rejected","reason":"off_tick"}
{"type":"ack","for":"cancel","order_id":5012,"status":"cancelled","remaining":4}
{"type":"ack","for":"cancel","order_id":5013,"status":"rejected","reason":"already_filled"}
{"type":"fill","order_id":5012,"trade_id":881,"side":"buy","price":10020,"qty":6,"remaining":4}
{"type":"cancelled","order_id":5020,"remaining":3,"reason":"market_unfilled"}
{"type":"book_update","seq":1043,"bids":[[10020,35],[10015,50]],"asks":[[10030,12]],"last_trade":10020}
{"type":"error","reason":"malformed"}
```

Both sides of a trade get a `fill` with the same `trade_id`. `side` is the side of the
order the fill belongs to, and `remaining` is what that order has left.

### Simulator and bot

The bot connects to the simulator, not to the engine. It gets the `ack`, `fill`,
`cancelled` and `book_update` messages above, plus `session_start`, `step`, `frozen`
and `session_end`. It sends `new_order`, `cancel` and `end_step`.

```json
{"type":"session_start","session":"seed-37","tick":5,"steps":6000,"step_ms":100,"max_inventory":100,"max_msgs_per_step":5}
{"type":"step","n":412,"t_ms":41200,"inventory":-12,"cash":-118450}
{"type":"end_step","n":412}
{"type":"frozen","reason":"inventory_breach","step":2203}
{"type":"session_end","pnl":48210,"inventory":7,"penalty":70}
```

Within a step the bot sees every `ack`, `fill` and `cancelled` for its orders since the
last step, then the latest `book_update`, then `step`. It answers with up to 5
`new_order` or `cancel` messages, then `end_step` with the same `n`. Cash, P&L and
penalty are integers in paise.
