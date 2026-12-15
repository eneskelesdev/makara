-- SPDX-License-Identifier: GPL-3.0-or-later
-- Schema v5 (T-053, more forgiving TMDB matching). Data only: no table change.

-- Files TMDB matching gave up on are tried once more with the new rules. Rows fixed by hand, extras and names that
-- could not be parsed stay as they are.
UPDATE media_files SET match_state = 'pending', unmatched_reason = NULL
WHERE match_state = 'unmatched' AND unmatched_reason IN ('no_result', 'ambiguous') AND manual_match = 0
  AND is_extra = 0;
