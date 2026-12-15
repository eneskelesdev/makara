-- SPDX-License-Identifier: GPL-3.0-or-later
-- Schema v3 (T-051). Column only (ALTER TABLE ... ADD COLUMN): no table rebuild, so the foreign key caveat of
-- docs/04-architecture.md ("Göçlerde FK uyarısı") does not apply.

-- kMediaNameParserVersion (MediaNameParser.h) of the folder's last completed scan; 0 = before T-051. ScanService parses
-- every file of a folder again, unchanged files included, while this is below the current parser version.
ALTER TABLE library_folders ADD COLUMN parser_version INTEGER NOT NULL DEFAULT 0;
