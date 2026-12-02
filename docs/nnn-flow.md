# nnn.c overview

Hand-trimmed from `src/nnn.c`: the main paths only.

```mermaid
flowchart TD
    A["main()"] --> B["options and environment"]
    B --> C["setup_config()"]
    C --> D["initcurses()"]
    D --> E["browse()"]
    E --> Z["quit: save session, history, cleanup()"]

    subgraph loop ["browse()"]
        F["begin: chdir, git_branch_update()"] --> G["populate()"]
        G --> H["redraw() + statusbar()"]
        H --> I["nochange: nextsel() waits for a key or event"]
        I --> J{"switch (sel)"}
        J -->|"cursor moves"| H
        J -->|"no change"| I
        J -->|"directory, context, view"| F
        J -->|"filter"| K["filterentries()"]
        J -->|"open, edit"| L["spawn()"]
        J -->|"copy, move, delete"| M["cpmvrm_selection(), xrm()"]
        J -->|"plugin"| N["run_plugin()"]
        K --> I
        L --> I
        M --> F
        N --> F
    end

    E -.-> F
    G --> O["dentfill(): read and stat entries, then sort"]
```

The arrows out of `switch (sel)` show the usual path; several cases also jump elsewhere on errors.

## cflow

Run from the repository root. `--cpp` is required: without it `cflow` silently loses `browse` and `populate`. Set this once per shell:

```sh
cf() { cflow --cpp='cc -E' -Isrc -I/opt/homebrew/include "$@" src/nnn.c 2>/dev/null; }
```

| Command | Shows |
|---|---|
| `cf --main=main --depth=2` | what `main` calls |
| `cf --main=browse --depth=2 \| less` | what `browse` calls |
| `cf --reverse --depth=2 \| less` | callers of each function (search `^redraw`) |
| `cf --tree --main=populate --depth=3` | tree lines |

The output includes libc calls such as `strcmp()`.
