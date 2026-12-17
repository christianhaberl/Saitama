# Terminal commands

The **Terminal** app takes typed commands. The same commands work over the USB
serial port (115200 baud), where the prompt is `OPS> `. Type `help` for the list.

Received messages also appear in the Terminal, as do replies from repeaters.

## Device

| Command | What it does |
|---|---|
| `help` | List the commands. |
| `get radio` | Show the radio settings. |
| `set name <name>` | Set the device name. |
| `set lat <deg>` / `set lon <deg>` | Set your position by hand. |
| `set freq`, `sf`, `bw`, `tx`, `cr` + value | Set a radio parameter. |
| `set af on\|off` | Forward (repeat) other nodes' packets. Off by default, as on a MeshCore companion: it has no hop limit, region or loop check, so leave relaying to repeaters. |
| `clock [analog]` | Show the time and start the clock screensaver. |
| `time <epoch-seconds>` | Set the clock. |
| `set timesrc <name\|hex>` / `set timesrc off` | Take the clock from a trusted node (see below). |
| `get timesrc` | Show the time source and when it last set the clock. |
| `memory` | Free memory. |
| `battery` | Battery voltage and level. |
| `reboot` | Restart. |
| `shutdown` | Power off (T-Deck: click the trackball to turn it back on). |
| `gps [on\|off\|intermittent]` | Set the GPS mode, or show its status. |
| `sd` | SD card status. Also `sd mount`, `sd unmount`, `sd restore`, `sd ls [path]`. |
| `identity show` | Show your node's public key. |
| `identity restore` | Restore the identity from the SD card backup. |
| `set storagepw <new>` / `set storagepw <current> <new>` | Change the storage password, as Settings > Storage Password does. The first form only while the factory default is set. 4-32 characters, no spaces. Never echoed. |
| `get storagepw` | Say whether the storage password is still the factory default. |
| `screenshot [name]` | Save a screenshot to the SD card. |
| `touch-cali` | Calibrate the touchscreen (T-Deck). `touch-cali reset` undoes it. |
| `saitama-scr` | Start the Saitama screensaver (T-Deck). |

**Clock from a trusted node.** Without a GPS fix the clock starts at the
firmware's build time after every power-on. `set timesrc <name>` (or 8 to 64
hex digits of the node's public key) picks a node with a good clock, for
example a companion radio on an always-on computer. From then on its adverts
and direct messages set the clock, unless GPS has set it in the last 30
minutes. Only that node's key counts: adverts are signed and DMs are
encrypted for you, so no other node can set your clock. The clock goes
forward to the node's time, and back only when it is more than 2 minutes
ahead. The node must have been heard (or saved with its key) when you set it.

## Messages and contacts

| Command | What it does |
|---|---|
| `card` | Print your business card, to share. |
| `import <card>` | Add a contact from someone's business card. |
| `import <file>.txt [--identity]` | Import contacts, repeaters and channels from `/import/<file>.txt`; `--identity` also replaces your identity. See [Moving to Saitama](Moving-to-Saitama). |
| `export [--with-key]` | Write contacts, repeaters and channels to `/export/`; `--with-key` adds your private key, unencrypted. |
| `list [n]` | List saved contacts (the last n). |
| `messages <n\|all>` / `clearmessages` | Show or clear the message log. |
| `find <id>` | Look up a contact by ID. |
| `to <name\|prefix>` then `send <text>` | Send a DM. |
| `public <text>` | Post on the Public channel. |
| `ch3 <text>` … `ch5 <text>` | Post on channel slot 3, 4 or 5. |
| `channels` | List the channels. |
| `channel <1-10>` | Show one channel, including its key in base64. |
| `setchannel <1-10> #<name> [psk]` | Set up a channel. |
| `clearcontacts` / `contacts delete <prefix>` | Remove contacts. |
| `advert [flood]` | Send an advert now. |
| `adverts` | Turn on or off showing adverts in the Terminal as they arrive. |
| `quiet` | Turn new-message popups off or on. |

## Routes and scopes

| Command | What it does |
|---|---|
| `trace <path>` | Trace a route (T-Deck). |
| `getpath <hex>` / `setpath <hex> <path>` | Show or set the route to a node. |
| `resetpath <hex>` / `reset path` | Forget a route. |
| `scope` / `scope #<region>` / `scope clear` | Show, set or clear the default region scope. |
| `pathsize [1\|2\|3]` | Routing hash size in bytes. |

## Repeaters

| Command | What it does |
|---|---|
| `repeaters [secs]` | Ask all repeaters for their status. |
| `replist` / `clearrep` | List or clear saved repeaters. |
| `repeateradmin <hex> [pass]` | Log in to a repeater as admin. |
| `repadmin [<hex>] <cmd>` | Send an admin command (log in first). Replies appear in the Terminal. |

`<hex>` is the start of the node's public key, as shown in Contacts or Repeaters.
