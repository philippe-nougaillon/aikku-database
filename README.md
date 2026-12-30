# Aikku Database

A keyboard-first custom SQLite tables and collections manager for Linux (Omarchy, GNOME, KDE Plasma, and other desktops), inspired by [Aikku Access](https://github.com/philippe-nougaillon/aikku-access). Model tables, define typed attributes and relations, attach embedded images and files, enter and edit records through dynamically generated forms, search and filter, query records in plain language with local Text-to-SQL (`llama.cpp`), compute formulas and footer aggregations, print formatted record lists or PDF reports, protect databases with password encryption, and import or export CSV collections.

![Aikku Database — Inventory Sample Table](screenshot.png)

## Features

- **Custom Tables & Attributes**: Create tables and define attributes of type `Text`, `Number`, `Euros`, `Date`, `Yes / No`, `List`, `Status` (colored badges), `Relation` (link to another table via `Table:Attribute`, e.g. `Clients:name`), `Formula` (e.g. `[Qty] * [Unit Price]`), `Tags`, `Stars` (`1–5`), `URL`, `Email`, `Image`, and `File` (embedded directly in SQLite).
- **Table Relations**: Reference records from another table with an interactive source table and display attribute picker, target validation, and choice chips (including an optional `None` option) in record forms.
- **Embedded Images & Click-to-Zoom Preview**: Pick images via the XDG desktop portal or drag-and-drop them onto record forms. Images are auto-oriented, resized if oversized, and stored inside the `.sqlite` database (`blobs` table) with lightweight `blob:<id>` references so undo/redo stays fast. Click any thumbnail in the grid or form to open a centered zoomable lightbox (`+`/`-`/`0`, scroll wheel, click to toggle 1×/2× zoom, drag to pan, `Esc` to close).
- **Embedded File Attachments**: Attach PDFs, text documents, spreadsheets, archives, or any file (up to 25 MB) via the file picker or drag-and-drop. Files appear as color-coded extension chips in the grid that open in your default desktop app on click, and can be exported back to disk with **Save as…**.
- **Ready-Made Sample Tables**: Choose from 8 curated collections — **Inventory** (25 tech & studio items), **Flowers** (12 botanical varieties), **Vinyl Records** (12 classic LPs), **Sportswear** (12 athletic products), **Projects** (10 projects with deadlines & budget formulas), **Tasks** (12 workflow tasks with due dates & tags), **Customers** (12 accounts with emails, URLs & revenue), and **Bank Balance** (15 signed transactions with live net balance) — with a progress indicator during creation.
- **Dynamic Record Forms**: Automatically builds and sizes an input form from each table's ordered attributes with required-field validation and "Save & add another" (`submit_and_refill`).
- **Adaptive Data Grid**: Auto-sizes columns to fit headers, cell values, and footer totals with horizontal scrolling (`Shift` + scroll wheel or trackpad) for wide tables, and right-aligns numeric columns (`Number`, `Euros`, and `Formula`) across headers, rows, and footers.
- **Search, Quick Filters & Sorting**: Full-text search across records (matching attachment filenames instead of internal IDs), per-attribute quick filters (`filtre` flag) and date-range filters, column sorting, and sticky footer `Sum` / `Average` aggregations.
- **Local Text-to-SQL Queries (`llama.cpp`)**: Press `A` (or click **Ask AI**) to ask natural-language questions about your tables using a local GGUF model via `llama.cpp` (lazily starting `llama-server` on first query, falling back to `llama-cli`, or connecting to an external `llama-server` URL). Queries run against an ephemeral, read-only SQLite snapshot of all tables (including evaluated formulas and attachment filenames), let you inspect or edit the generated SQL directly, view arbitrary `SUM`/`AVG`/`GROUP BY`/`JOIN` results, jump to matching records, and apply results as a filter on the main grid.
- **Record Selection, Printing & PDF Reports**: Check individual records (or toggle all visible rows) in any table and print them via the native XDG print portal (`Ctrl+P`) or save them directly to PDF. Choose between a clean **Table list** or **Record cards** layout with live WYSIWYG page preview, automatic Portrait/Landscape orientation, embedded thumbnails, status badges, and recomputed `Sum` / `Avg` totals for the selected records.
- **CSV Import & Export**: Import CSV files into a new table (auto-detecting `Text`, `Number`, `Date`, and `Yes / No` columns) or export any table to CSV.
- **Single SQLite Database**: Stores all tables, fields, values, and embedded image/file blobs in `~/.local/share/aikku-database/aikku-database.sqlite` (or any `.sqlite` file passed on the command line or opened via the XDG desktop portal).
- **Password Encryption & Auto-Lock**: Optionally encrypt any `.sqlite` database file at rest with `libsodium` (Argon2id key derivation + XChaCha20-Poly1305 authenticated encryption), leaving all tables, records, images, and attachments unreadable without your password. Set, change, or remove a password per database (`P`), lock on demand (`L`), and auto-lock after configurable inactivity (default 5 minutes).
- **Omarchy & Cross-Distro Linux Native**: On Omarchy, follows the full Omarchy theme palette (light and dark), Hyprland window rounding via its event socket, and all 50 Omarchy system languages live (including right-to-left layouts for Arabic, Hebrew, Persian, and Urdu). On other Linux desktops (GNOME, KDE Plasma, COSMIC, etc.), automatically follows your system locale and XDG desktop portal light/dark & accent color preferences.

## Sample Collections

Click **Sample table** (or **Load sample** when empty) to choose from 8 ready-made collections:

| Collection | Records | Highlights |
| --- | :---: | --- |
| **Inventory** | 25 | Bundled product photos (`Image`), categories, status badges, `[Qty] * [Price]` formula, `Stars`, footer `Sum` / `Average` |
| **Flowers** | 12 | Botanical studio photos (`Image`), blooming seasons, availability badges, `[Stems] * [Price]` formula, fragrance `Stars` |
| **Vinyl Records** | 12 | Studio vinyl cover photos (`Image`), albums & artists, genres, condition badges, release year, collection value `Sum`, `Stars` |
| **Sportswear** | 12 | Athletic gear photos (`Image`), sport categories, stock status, `[Stock] * [Price]` formula, customer `Stars` |
| **Projects** | 10 | Client tracking, status phases, `Due Date` range filter, `Budget` / `Spent`, `[Budget] - [Spent]` `Remaining` formula |
| **Tasks** | 12 | Workstream categories, workflow status, `Due Date` range filter, `Hours` sum, `Tags` quick filter, `Done` (`Yes / No`) |
| **Customers** | 12 | Accounts & contacts, tier badges, country filter, `Email`, `Website` (`URL`), `Annual Value` sum, `Active` (`Yes / No`) |
| **Bank Balance** | 15 | `Date` range filter, categories, `Income` / `Expense` / `Transfer` / `Savings` pills, signed `Amount` with live net balance `Sum`, `Cleared` (`Yes / No`), `Tags` |

## Screenshots

| Sample Table Chooser (8 Presets) | Click-to-Zoom Image Preview |
| :---: | :---: |
| ![Sample Table Chooser](screenshots/sample-chooser.png) | ![Click-to-Zoom Image Preview](screenshots/image-preview.png) |
| **Create a New Table (Step 1)** | **Define Table Attributes (Step 2: Types, Formulas & Relations)** |
| ![Create a New Table](screenshots/new-table.png) | ![Define Table Attributes](screenshots/table-attributes.png) |
| **Dynamic Record Form (Image & PDF File Fields)** | **Sportswear Sample Collection** |
| ![Dynamic Record Form](screenshots/record-form.png) | ![Sportswear Sample Collection](screenshots/sportswear-table.png) |
| **Projects (Budgets, Due Dates & Formulas)** | **Bank Balance (Date Filter, Signed Euros & Net Sum)** |
| ![Projects Sample Collection](screenshots/projects-table.png) | ![Bank Balance Sample Collection](screenshots/bank-balance.png) |
| **Password Protection & Auto-Lock Settings** | **Locked Database Unlock Screen** |
| ![Password Protection & Auto-Lock Settings](screenshots/password-protection.png) | ![Locked Database Unlock Screen](screenshots/database-locked.png) |
| **Print Records Dialog (Live WYSIWYG Preview)** | **Formatted Print / PDF Output (Selected Records & Totals)** |
| ![Print Records Dialog](screenshots/print-dialog.png) | ![Formatted Print / PDF Output](screenshots/print-table-pdf.png) |
| **Ask AI (Text-to-SQL Results & Table Filter)** | **Ask AI (GROUP BY Summary & Local llama.cpp Settings)** |
| ![Ask AI Text-to-SQL Results](screenshots/ai-query-results.png) | ![Ask AI Summary & Model Settings](screenshots/ai-query-summary.png) |

## Local Text-to-SQL Queries

Ask natural-language questions about your tables completely offline using a local [`llama.cpp`](https://github.com/ggml-org/llama.cpp) model — no cloud API key required and your records never leave your machine:

| Natural-Language Query & Table Filter (`Vinyl Records`) | Aggregation Summary & Local Model Settings (`Inventory`) |
| :---: | :---: |
| ![Ask AI Text-to-SQL Results](screenshots/ai-query-results.png) | ![Ask AI Summary & Model Settings](screenshots/ai-query-summary.png) |

- **Natural Language or Direct SQL**: Press `A` (or click **Ask AI** in the toolbar) to open the Text-to-SQL dialog. Type a question in plain language (e.g. `albums over 50€ sorted by price`, `total inventory value by category`, `uncleared transactions`) and press `Enter` — or write/edit a SQLite `SELECT` query directly in the SQL editor and run it with `Ctrl+Enter` (**Run SQL**).
- **Safe, Read-Only Relational Snapshot**: Queries run against an ephemeral in-memory SQLite snapshot (`PRAGMA query_only = ON`) with every Aikku table materialized as a flat, typed SQL table — including dynamically computed `Formula` values, numeric `Euros`/`Number` columns, `1`/`0` booleans for `Yes / No`, and resolved filenames for `Image`/`File` attachments. Single-statement `SELECT` / `WITH … SELECT` validation blocks any mutating SQL, and unquoted multi-word table or column names (such as `Vinyl Records` or `Annual Value`) are automatically quoted safely.
- **Focused Scope & Cross-Table JOINs**: Defaults to **This table** (the active table plus any tables linked by `Relation` fields) for fast, focused answers, with a one-click **All tables** toggle when you want to `JOIN` across multiple tables and a **Schema** toggle to inspect the exact SQLite DDL.
- **Filter Table & Jump to Records**: View arbitrary `COUNT`, `SUM`, `AVG`, `GROUP BY`, and `JOIN` results directly in the dialog. Whenever a query returns matching rows from the current table (`record_index`), click any row to jump straight to that record or click **Apply to table (N)** to filter the main grid (dismissible from the `AI filter (N) ×` pill).
- **Managed Local `llama.cpp` or External Server**:
  - **Local GGUF (`llama.cpp`)**: Lazily starts `llama-server` on a local loopback port on your first query (keeping app startup instant and subsequent queries warm in memory, with automatic fallback to `llama-cli`). Automatically discovers `.gguf` models in `~/.local/share/aikku-database/models/` (and `~/.cache/llama.cpp/`), or pick any `.gguf` file via the native XDG portal (**Choose .gguf…**).
  - **External `llama-server`**: Switch to **External llama-server** in **Model settings** to connect to an already-running OpenAI-compatible local server (e.g. `http://127.0.0.1:8080`).
  - **Quick Setup (CPU-friendly)**: Install `llama-cpp` (`omarchy-pkg-add llama-cpp` on Omarchy/Arch, or place `llama-server` in `~/.local/bin`) and drop a small SQL-capable GGUF model such as `qwen2.5-coder-1.5b-instruct-q4_k_m.gguf` into `~/.local/share/aikku-database/models/`.
- **Headless CLI**: Run Text-to-SQL or read-only SQL queries from scripts and coding agents without a display:

```bash
aikku-database ask "albums over 50€ sorted by price" --table "Vinyl Records" --json
aikku-database sql 'SELECT "Category", COUNT(*), ROUND(SUM("Total"), 2) FROM "Inventory" GROUP BY "Category"'
```

## Printing & PDF Reports

Select any subset of records in the current table and print a clean, publication-ready list directly to a printer or save it as a PDF:

- **Multi-Record Selection**: Check individual rows using the leftmost checkbox column (or press `S` on the focused row), toggle all visible rows with the header checkbox (or `Ctrl+A`), or clear the selection from the `N selected ×` pill in the filter bar. The **Print** toolbar button shows the selected count (`Print (N)`).
- **Flexible Scope**: Press `Ctrl+P` (or click **Print**) to print **Selected records** (default when rows are checked), **Filtered records** / **All table records** (respecting your active search, filters, and sort order), or just the **Current record (#X)**.
- **Two Clean Presentations**: Switch between a crisp **Table list** (repeating column headers across pages, zebra striping, wrapped cells, embedded image thumbnails, colored status pills, star ratings, right-aligned numbers/Euros/formulas, and a bold `∑` totals row) and **Record cards** (2-column bordered cards with header status badge, photo thumbnail, and aligned attribute rows).
- **Live WYSIWYG Preview & Page Setup**: Preview every page before printing (`Left` / `Right` to flip pages) with the exact same C++ renderer used for final output. Choose **Auto**, **Portrait**, or **Landscape** orientation, **A4** or **US Letter** paper, and toggle images, recomputed `Sum` / `Avg` totals (calculated strictly over the printed records), and record numbers.
- **Native Desktop Printing & Atomic PDF Export**: **Print…** hands off to the system print dialog over `org.freedesktop.portal.Print` (native on Omarchy, GNOME, KDE Plasma, and Flatpak), and **Save PDF…** writes a 300 DPI vector PDF atomically via `QSaveFile`.

## Password Protection & Encryption

Any `.sqlite` database can be encrypted at rest independently so its tables, records, embedded images, and attached files cannot be read without your password:

- **Strong Local Encryption**: Uses `libsodium` with **Argon2id** key derivation and **XChaCha20-Poly1305** authenticated encryption, generating a fresh random nonce on every atomic save (`QSaveFile`). Unencrypted `.sqlite` files continue to open directly without changes.
- **Set, Change, or Remove per Database**: Press `P` (or click **Protect database** / **Password** in the sidebar) to encrypt the current database, change its password, or permanently decrypt it back to a plain SQLite file.
- **Lock Anytime & Auto-Lock**: Press `L` (or click **Lock** in the sidebar) to immediately clear in-memory data, wipe the private runtime workspace, and show the lock screen. Configure **Auto-lock after inactivity** (`Off`, `1`, `5`, `15`, or `30 min`; defaults to `5 min`) to lock automatically when idle.
- **No Backdoor**: Keys exist only in memory while unlocked and are zeroed on lock or exit. Keep a safe copy of your password — forgotten passwords cannot be recovered.

## Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Space` | Add a new record (or create a table / define attributes when empty) |
| `Enter` | Edit the selected record |
| `Up` / `Down` | Select previous / next record |
| `S` | Check / uncheck the current record for printing |
| `Ctrl+A` | Check / uncheck all visible records |
| `X` / `Delete` | Delete the selected record |
| `N` | Create a new table |
| `R` | Rename or edit the current table |
| `F` | Manage table attributes (schema) |
| `1`–`9` | Switch to table 1–9 |
| `/` | Focus the search box |
| `A` | Ask AI (local Text-to-SQL query via `llama.cpp`) |
| `I` | Import a CSV file into a table |
| `E` | Export the current table to CSV |
| `Ctrl+P` | Print selected or filtered records (with live preview & Save PDF) |
| `O` | Open a SQLite database file |
| `P` | Password & auto-lock settings (encrypt, change, or remove password) |
| `L` | Lock the current encrypted database |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo |
| `+` / `-` / `0` | Zoom in / out / reset in the image preview lightbox |
| `Left` / `Right` | Previous / next page inside the Print preview dialog |
| `Esc` | Close the active preview, dialog, or clear search |
| `?` | Show keyboard shortcuts overlay |
| `Q` / `Ctrl+Q` | Quit (asks first if a form has unsaved changes; `Ctrl+Q` also works when locked) |

## Headless CLI

`aikku-database` includes headless commands for scripts and coding agents:

```bash
aikku-database tables [--db <path>] [--password-env <VAR>] [--json]
aikku-database check [--db <path>] [--password-env <VAR>] [--json]
aikku-database import <file.csv> [--db <path>] [--password-env <VAR>] [--json]
aikku-database export <table-name> <output.csv> [--db <path>] [--password-env <VAR>] [--json]
aikku-database print <table-name> <output.pdf> [--records 1,2,3] [--layout table|cards] [--orientation auto|portrait|landscape] [--paper a4|letter] [--db <path>] [--password-env <VAR>] [--json]
aikku-database sql "<SELECT ...>" [--table <name>] [--db <path>] [--password-env <VAR>] [--json]
aikku-database ask "<question>" [--table <name>] [--model <path.gguf>] [--server <url>] [--db <path>] [--password-env <VAR>] [--json]
aikku-database skill [install]
```

## Desktop Integration

`aikku-database` runs natively on both Omarchy and standard Linux desktops (Wayland or X11) with no hard dependency on Omarchy or Hyprland:

- **Omarchy**: Follows the active `colors.toml` palette (light and dark), Hyprland window rounding via its event socket, and `~/.config/omarchy/language` live.
- **GNOME, KDE Plasma, COSMIC & other Linux desktops**: Automatically follows your system locale (`LANG`, with all 50 languages built in) and listens live to the XDG desktop portal (`org.freedesktop.appearance`) for light/dark mode and desktop accent color. File pickers and printing use the standard `xdg-desktop-portal` (`FileChooser` and `Print`) interfaces.

## Languages

`aikku-database` ships with built-in translations for all **50 languages** supported by Omarchy Linux, including CLDR plural rules, localized number/date formatting, and full right-to-left (RTL) layout mirroring for Arabic, Hebrew, Persian, and Urdu:

> Arabic (`ar`), Bengali (`bn`), Bulgarian (`bg`), Catalan (`ca`), Chinese Simplified (`zh-CN`), Chinese Traditional (`zh-TW`), Croatian (`hr`), Czech (`cs`), Danish (`da`), Dutch (`nl`), English (`en`), Estonian (`et`), Filipino (`fil`), Finnish (`fi`), French (`fr`), German (`de`), Greek (`el`), Hebrew (`he`), Hindi (`hi`), Hungarian (`hu`), Icelandic (`is`), Indonesian (`id`), Irish (`ga`), Italian (`it`), Japanese (`ja`), Korean (`ko`), Latvian (`lv`), Lithuanian (`lt`), Malay (`ms`), Norwegian (`no`), Persian (`fa`), Polish (`pl`), Portuguese — Brazil (`pt-BR`), Portuguese — Portugal (`pt`), Romanian (`ro`), Russian (`ru`), Serbian (`sr`), Sinhala (`si`), Slovak (`sk`), Slovenian (`sl`), Spanish — Mexico (`es-MX`), Swahili (`sw`), Swedish (`sv`), Tamil (`ta`), Thai (`th`), Turkish (`tr`), Ukrainian (`uk`), Urdu (`ur`), Uzbek (`uz`), Vietnamese (`vi`).

On **Omarchy**, changing the language under **Setup → Region → Language** updates the window live without restarting. On other Linux desktops, the app automatically selects the matching language from your system locale (`LANG`).

## Build, Test & Install

### Flatpak (Ubuntu, Fedora, Mint, SteamOS & other Linux distros)

**Install the prebuilt Flatpak bundle from GitHub Releases** (fastest, no compiler needed):

```bash
flatpak remote-add --if-not-exists --user flathub https://dl.flathub.org/repo/flathub.flatpakrepo
curl -LO https://github.com/philippe-nougaillon/aikku-database/releases/latest/download/aikku-database.flatpak
flatpak install --user aikku-database.flatpak
flatpak run io.github.philippe_nougaillon.AikkuDatabase
```

*(Flatpak automatically pulls the required `org.kde.Platform//6.10` runtime from Flathub.)*

**Or build the Flatpak locally from source** using [flatpak/io.github.philippe_nougaillon.AikkuDatabase.yml](flatpak/io.github.philippe_nougaillon.AikkuDatabase.yml):

```bash
git clone https://github.com/philippe-nougaillon/aikku-database.git
cd aikku-database
flatpak remote-add --if-not-exists --user flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user flathub org.kde.Platform//6.10 org.kde.Sdk//6.10
flatpak-builder --user --install --force-clean build-flatpak flatpak/io.github.philippe_nougaillon.AikkuDatabase.yml
flatpak run io.github.philippe_nougaillon.AikkuDatabase
```

In Flatpak, `llama-server` is bundled out of the box (drop `.gguf` models in `~/.var/app/io.github.philippe_nougaillon.AikkuDatabase/data/aikku-database/models/`, pick any `.gguf` file via **Choose .gguf…**, or connect to a host `llama-server`). The default database lives at `~/.var/app/io.github.philippe_nougaillon.AikkuDatabase/data/aikku-database/aikku-database.sqlite`, and you can open or export `.sqlite` and `.csv` files anywhere on disk through the native XDG desktop portal dialog.

### Build from source (Arch / Omarchy, Ubuntu / Debian, Fedora)

Requires Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg`), `cmake`, and `libsodium`:

```bash
bin/build
bin/test
cmake --install build --prefix ~/.local
```

- **Ubuntu / Debian**: `sudo apt install build-essential cmake pkg-config libsodium-dev qt6-base-dev qt6-declarative-dev libqt6sql6-sqlite libqt6svg6 qml6-module-qtquick-controls qml6-module-qtquick-layouts`
- **Fedora**: `sudo dnf install gcc-c++ cmake pkgconf-pkg-config libsodium-devel qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel qt6-qtwayland`

## License

MIT. See `LICENSE`.
