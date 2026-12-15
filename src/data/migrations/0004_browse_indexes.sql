-- SPDX-License-Identifier: GPL-3.0-or-later
-- Schema v4 (T-017, LibraryQueries). Indexes only: no table change.

-- A pending file joins the item of a matched file with the same parsed movie title + year (movies) or the same
-- series_group_key (episodes), so a matched item's new file adds no second "pending" poster until it is matched
-- (LibraryQueries). Both look-ups run once per pending file.
CREATE INDEX idx_files_parsed_movie ON media_files(parsed_title, parsed_year);
CREATE INDEX idx_files_series_group ON media_files(series_group_key);
