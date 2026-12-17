-- SPDX-License-Identifier: GPL-3.0-or-later
-- Schema v6 (T-044, US-032): what is remembered about video files that are not in the library, by absolute path. New
-- tables only; nothing of the library refers to them.
CREATE TABLE external_playback_state (
    id INTEGER PRIMARY KEY,
    path TEXT NOT NULL UNIQUE,        -- absolute, symbolic links resolved
    position_s REAL,                  -- NULL = no saved position
    duration_s REAL,
    last_played_at INTEGER,
    audio_track TEXT,                 -- "aid:<n>"
    subtitle_track TEXT,              -- "sid:<n>" | "ext:<external_playback_subtitles.id>" | "off"
    sub_delay_ms INTEGER NOT NULL DEFAULT 0
);

-- Like external_subtitles.
CREATE TABLE external_playback_subtitles (
    id INTEGER PRIMARY KEY,
    file_id INTEGER NOT NULL REFERENCES external_playback_state(id) ON DELETE CASCADE,
    stored_path TEXT NOT NULL,        -- subtitles/external-<file_id>/<name> (copy converted to UTF-8)
    display_name TEXT,
    language TEXT,
    source TEXT NOT NULL CHECK (source IN ('file', 'opensubtitles')),
    provider_file_id TEXT,
    added_at INTEGER NOT NULL
);
CREATE INDEX idx_external_playback_subtitles_file ON external_playback_subtitles(file_id);
