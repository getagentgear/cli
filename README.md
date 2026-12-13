# AgentGear

AgentGear is a helper for Claude Code. This free launcher starts Claude Code without the startup
banner. No logo, no version line, no model line, no working directory line. You get the prompt and
nothing else, and whatever was on your screen before stays there.

Everything else Claude Code prints comes through as it is. Trust prompts, settings warnings, the
first-run setup, notices, the whole interface. AgentGear only removes the three banner lines.

Claude Code has no option to turn the banner off (see issues
[#21210](https://github.com/anthropics/claude-code/issues/21210) and
[#2254](https://github.com/anthropics/claude-code/issues/2254)). This is the missing switch.

## Install

One line, Linux or macOS:

```sh
curl -fsSL https://getagentgear.com/install.sh | sh
```

The script downloads the release for your machine, checks it against `SHA256SUMS`, and puts it in
`/usr/local/sbin` as `claude` with an `agx` link next to it, plus `agx-memory` (about 2 MB, see
[Memory](#memory)). To leave `agx-memory` out, end the line with `sh -s -- --no-memory`. It asks for `sudo` only for that last
copy. To avoid `sudo`, pick a folder you own:

```sh
curl -fsSL https://getagentgear.com/install.sh | PREFIX="$HOME/bin" sh
```

Prefer to do it by hand? Download the file for your machine from the
[latest release](https://github.com/getagentgear/cli/releases/latest) and check it against
`SHA256SUMS`. Then put it somewhere in your `PATH` ahead of Claude Code's own `claude`:

```sh
chmod +x agentgear-linux-x86_64
sudo mv agentgear-linux-x86_64 /usr/local/sbin/claude
sudo ln -s /usr/local/sbin/claude /usr/local/sbin/agx
hash -r
claude --version
```

Files are named `agentgear-linux-x86_64`, `agentgear-linux-arm64`,
`agentgear-darwin-x86_64` and `agentgear-darwin-arm64`.

Claude Code's own `claude` may still win if it sits earlier in your `PATH`. In that case add an
alias to your shell profile:

```sh
alias claude=/usr/local/sbin/claude
```

### Build it yourself

You need a C compiler and `make`. Linux and macOS are supported.

```sh
make
sudo make install
```

`make install` copies the binary to `/usr/local/sbin/claude` and adds an `agx` link next to it. You
can change the location with `PREFIX`, `DEST`, `ALIAS` (set it empty to skip the link) and
`SOURCE`:

```sh
PREFIX="$HOME/bin" make install
```

## Uninstall

One line, the same way you installed:

```sh
curl -fsSL https://getagentgear.com/uninstall.sh | sh
```

It removes the `claude` launcher, the `agx` link and `agx-memory`, and nothing else. Before it deletes a `claude`
it checks that the file is AgentGear, so Claude Code's own `claude` is never touched. Afterwards
the name `claude` goes back to Claude Code. If you added an alias for it to your shell profile,
remove that line yourself.

If you installed into a folder of your own, name it again:

```sh
curl -fsSL https://getagentgear.com/uninstall.sh | PREFIX="$HOME/bin" sh
```

To see what it would remove without removing anything, add `DRY_RUN=1` the same way. It uses
`sudo` only when the folder is not yours to write to.

AgentGear Pro keeps its licence, profiles and sync files in `~/.agentgear`. The script leaves
that folder alone and tells you how to delete it. Pro profiles hold separate Claude logins, so
check before you remove it. Your memories are in the same folder, in `~/.agentgear/memory`. If you
ran `agx memory setup`, the script prints `claude mcp remove --scope user agx-memory`, which takes
`agx-memory` out of Claude Code. From a clone, `make uninstall` runs the same script.

Once `agx` is installed you can also ask it to remove itself:

```sh
agx uninstall
```

It removes the launcher, the `agx` link, `agx-memory` and the Pro program (`~/.agentgear/pro`), and it
keeps your Pro licence, profiles, sync files and memories. `agx uninstall --dry-run` shows what it would remove first.
`agx uninstall --purge` also deletes `~/.agentgear`, after you type `yes`; add `--yes` to skip the
question when there is no terminal. It never asks for `sudo` on its own: when the folder is not
yours to write to, it prints `sudo agx uninstall` and stops. It only works under the name `agx`, so
`claude uninstall` still goes to Claude Code. Versions before 0.3.1 do not have this command; use
the script above.

## Updating

The free launcher does not update itself. Run the install line again and you have the newest
version.

`agx update` is part of AgentGear Pro. With Pro installed it runs `agx pro update`, which checks
your licence and then replaces the Pro program with the newest signed release. Without Pro it
tells you how to get Pro and how to update the free launcher by hand. Do not run it with `sudo`:
Pro keeps its files in your home folder, and `agx update` stops if you try. `claude update` is
not touched; it still goes to Claude Code.

## Use

Run `claude` or `agx` the way you always have. Every argument goes straight to Claude Code.

```sh
agx
agx --model opus
agx -p "summarise this repository"
claude update
```

`claude --version` shows which launcher is running, the Pro version when Pro is installed, and
which Claude Code it found. Claude Code's own version follows:

```
AgentGear 0.1.0
  launcher:     /usr/local/sbin/claude
  pro:          0.3.0 (~/.agentgear/pro)
  claude code:  /home/you/.local/bin/claude
2.1.304 (Claude Code)
```

When the output is not a terminal, for example `claude -p "..." | cat` or a script, AgentGear
steps aside and runs Claude Code directly.

## How it finds Claude Code

In this order:

1. `AGENTGEAR_CLAUDE_PATH`, if set.
2. `~/.local/bin/claude`, unless that is AgentGear itself.
3. `~/.local/bin/claude.real`.
4. The first `claude` in your `PATH` that is not AgentGear.

If nothing is found it tells you and exits with status 127.

## Settings

| Variable | What it does |
|---|---|
| `AGENTGEAR_CLAUDE_PATH` | Use this Claude Code binary and skip the search. |
| `AGENTGEAR_DEBUG=1` | Print what was removed, and when the watch stopped, on stderr. |
| `AGENTGEAR_PRO_PATH` | Where the Pro binary lives, if not `~/.agentgear/pro`. |

Exit status is Claude Code's own. If Claude Code is killed by a signal you get 128 plus the signal
number. 127 means Claude Code was not found. 1 means AgentGear itself failed, with one line on
stderr saying what went wrong.

## How it works

AgentGear runs Claude Code inside a pseudoterminal and passes bytes between it and your
terminal. For the first few seconds it watches Claude Code's output for the banner block: three
lines that start with the logo colour and end with the banner's line ending. When it sees that
block it drops it. The watch window extends with every key you press, because the banner can come
after a dialog that waits for you. It opens again after a window resize, because Claude Code
redraws the banner then.

Nothing is ever held back for long. Bytes that cannot be part of a banner go to your terminal at
once, and anything undecided is released after 200 ms.

Before starting Claude Code, AgentGear sets `CLAUDE_CODE_DISABLE_ALTERNATE_SCREEN=1` so the
banner lands on the normal screen, and `CLAUDE_CODE_DISABLE_MOUSE_CLICKS=1` because the bridge is
meant for the keyboard.

## Tests

```sh
make test
```

The tests replay real Claude Code output recorded in `tests/fixtures/` through the filter, whole
and one byte at a time, and compare the result with `tests/expected/`. `tests/pty_check.py` runs
the built binary in a pseudoterminal and checks that the banner is gone and the rest is intact.

## Memory

`agx-memory` gives Claude Code a long-term memory that stays on your computer. Claude saves facts,
decisions and preferences in it and looks them up in later sessions. It is off until you turn it
on:

```sh
agx memory setup
```

This shows and then runs Claude Code's own `claude mcp add` command, so Claude Code starts
`agx-memory` in every session. `agx memory setup --remove` takes it out again. AgentGear changes
Claude Code's settings only here, and only after you say yes.

The memories are in `~/.agentgear/memory/default.db`, a SQLite file only you can read. Nothing
leaves your computer. To see and delete them yourself:

| Command | What it does |
|---|---|
| `agx memory search <words>` | memories that contain these words |
| `agx memory show <id>` | every field of one memory |
| `agx memory forget <id>` | deletes one memory, after asking |
| `agx memory stats` | where the file is and how many memories it holds |
| `agx memory export <file>` / `import <file>` | a JSON copy, for a backup or another computer |

Search is by keywords, with word stems, ranked with each memory's importance. There is no
meaning-based search, so a memory is found by the words it contains. Content that looks like a key,
token or password is refused. The tools have the same names as the Mnemosyne memory server, so the
same prompts work with either.

## Pro

The free launcher stays free and open source. AgentGear Pro is a separate paid program that adds
profiles for several Claude Code accounts, a header line you choose instead of the banner, config
sync between your machines, updates with `agx update`, and other model providers. Buy it at
[agentgear.com/pro](https://getagentgear.com/pro).

Other model providers: some providers offer an API that works like Anthropic's, so Claude Code can
run on their models. With Pro, `agx provider add` saves your own key for such a provider (it asks for
the key without showing it, checks it with one short request, and keeps it in a file only you can
read), and `agx +<name>` starts one Claude Code session on that provider. Your Claude Code settings
are not changed. Plain `agx` stays on Anthropic: to use a provider without `+<name>`, give it a
profile (`agx @<name>`), and `agx default` brings plain `agx` back to the default profile.
By default every such session says which provider it uses when it starts. Only providers with an Anthropic-compatible API work; AgentGear does not
translate between API formats. Anthropic does not support Claude Code on other providers' models,
so features such as Remote Control are off in those sessions.

Memory with Pro: `agx memory` adds a menu to connect a memory server you run (such as Mnemosyne) or
use `agx-memory`, a memory per profile, memory turned off for chosen providers, and reminders that
make Claude look up the memory when a session starts. With Pro, `agx memory setup` wires
`agx-memory` into each session instead of changing Claude Code's settings.

To install it, run this and type the licence key from your Gumroad receipt when asked:

```sh
agx pro install
```

It works out your system, checks the key, downloads the right Pro build, verifies it and installs
it in `~/.agentgear`. The key does not show as you type. To skip the question, use
`agx pro install --key - < keyfile`. If you already have the downloaded file, `agx pro install <file>`
installs from it. A key saved by an earlier install is used without asking.

Once Pro is installed, `agx` hands the Pro commands and every normal launch over to it, so your
default profile and header apply. If Pro cannot start, `agx` says so and starts Claude Code anyway.
`agx --version` stays with the free launcher.

## Licence

MIT. See `LICENSE`.
