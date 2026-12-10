-- SPDX-License-Identifier: GPL-3.0-or-later
-- Schema v2 (T-012, ScanService). Columns only (ALTER TABLE ... ADD COLUMN): no table rebuild, so the foreign key
-- caveat of docs/04-architecture.md ("Göçlerde FK uyarısı") does not apply.

-- Episodes only: 1 when the season was not in the path and season 1 was assumed (ParsedMedia::seasonAssumed);
-- T-015 maps such (often absolute) episode numbers with the TMDB season list.
ALTER TABLE media_files ADD COLUMN parsed_season_assumed INTEGER NOT NULL DEFAULT 0;
-- 1 = bonus material (trailer, featurette, ...; MediaNameParser isExtra()). Kept so no file is lost (US-019): such a
-- row is 'unmatched' / 'parse_failed', never sent to TMDB, not on shelves, listed in Unmatched.
ALTER TABLE media_files ADD COLUMN is_extra INTEGER NOT NULL DEFAULT 0;
