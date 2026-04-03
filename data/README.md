# Data Directory

Storage for market data, session configurations, and reference material used in strategy analysis and development.

## Structure

| Directory    | Purpose                                              |
|-------------|------------------------------------------------------|
| `market/`    | MNQ price/volume data exports (.csv, .scid)         |
| `sessions/`  | CME session templates, trading calendar data         |
| `reference/` | Contract specifications, margin tables, tick values  |

## Conventions

- **Naming**: Use format `MNQ_<timeframe>_<YYYYMMDD>_<YYYYMMDD>.<ext>` (e.g., `MNQ_5min_20250101_20250331.csv`)
- **Large files**: Most data files are `.gitignore`-d by default. Use `git add -f <file>` to track specific files, or configure Git LFS for large datasets.
- **Sierra Chart exports**: Use Sierra Chart's "Export Intraday Data" to generate `.csv` files for analysis in Python/notebooks.
- **Session templates**: Document any custom CME session templates used with the studies (default: RTH 9:30-16:00 ET).

## Data Sources

- Sierra Chart intraday data feeds
- CME Group contract specifications
- Broker margin requirement tables
