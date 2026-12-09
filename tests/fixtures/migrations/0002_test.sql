-- SPDX-License-Identifier: GPL-3.0-or-later
-- Test-only migration (tst_database): v1 -> v2 must keep v1 data and run exactly once.
ALTER TABLE library_folders ADD COLUMN test_note TEXT;
UPDATE library_folders SET test_note = 'migrated; v2';
CREATE TABLE test_v2_runs (id INTEGER PRIMARY KEY, note TEXT NOT NULL);
INSERT INTO test_v2_runs (note) VALUES ('applied once');
