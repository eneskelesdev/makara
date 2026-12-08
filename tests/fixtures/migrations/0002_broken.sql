-- SPDX-License-Identifier: GPL-3.0-or-later
-- Test-only migration (tst_database): fails half way; nothing of it may remain and user_version must stay 1.
CREATE TABLE test_half_done (x INTEGER);
INSERT INTO test_half_done VALUES (1);
UPDATE library_folders SET rel_path = 'changed by a broken migration';
INSERT INTO table_that_does_not_exist VALUES (1);
