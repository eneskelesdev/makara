-- SPDX-License-Identifier: GPL-3.0-or-later
-- Schema v1 (docs/04-architecture.md "Veri modeli", ADR-003). Times are Unix epoch seconds (INTEGER).
-- Applied by Database inside one transaction; PRAGMA user_version is set by Database, not here.

-- Last seen disk information (display: disk name).
CREATE TABLE volumes (
    uuid TEXT PRIMARY KEY,
    label TEXT,
    last_mount_point TEXT,
    last_seen_at INTEGER
);

CREATE TABLE library_folders (
    id INTEGER PRIMARY KEY,
    identity_mode TEXT NOT NULL CHECK (identity_mode IN ('uuid', 'path')),
    volume_uuid TEXT,                 -- set in uuid mode (volumes.uuid), NULL in path mode
    rel_path TEXT NOT NULL,           -- uuid: relative to the file system root ("/Filmler"); path: absolute path
    last_abs_path TEXT NOT NULL,      -- last resolved full path (Settings: "current path")
    previous_abs_path TEXT,           -- previous path if it changed ("disk mounted at a new path")
    added_at INTEGER NOT NULL,
    last_scan_at INTEGER,
    CHECK ((identity_mode = 'uuid') = (volume_uuid IS NOT NULL)),
    UNIQUE (identity_mode, volume_uuid, rel_path)
);
-- UNIQUE above treats NULL volume_uuid values as distinct, so path-mode folders need their own unique index.
CREATE UNIQUE INDEX idx_folders_path ON library_folders(rel_path) WHERE identity_mode = 'path';

CREATE TABLE media_files (
    id INTEGER PRIMARY KEY,
    folder_id INTEGER NOT NULL REFERENCES library_folders(id) ON DELETE CASCADE,
    rel_path TEXT NOT NULL,           -- relative to the folder
    size_bytes INTEGER,
    mtime INTEGER,
    added_at INTEGER NOT NULL,
    presence TEXT NOT NULL DEFAULT 'present' CHECK (presence IN ('present', 'missing')), -- US-030
    parsed_kind TEXT NOT NULL CHECK (parsed_kind IN ('movie', 'episode', 'unknown')),
    parsed_title TEXT,
    parsed_year INTEGER,
    parsed_season INTEGER,
    parsed_episode INTEGER,
    series_group_key TEXT,            -- normalize(series name) + series root folder (US-020 group)
    match_state TEXT NOT NULL CHECK (match_state IN ('pending', 'matched', 'unmatched')),
    unmatched_reason TEXT CHECK (unmatched_reason IN ('parse_failed', 'no_result', 'ambiguous')),
    manual_match INTEGER NOT NULL DEFAULT 0, -- 1 = fixed by hand, scans never change it
    movie_id INTEGER REFERENCES movies(id) ON DELETE SET NULL,
    episode_id INTEGER REFERENCES episodes(id) ON DELETE SET NULL,
    UNIQUE (folder_id, rel_path)
);
CREATE INDEX idx_files_added ON media_files(added_at DESC);
CREATE INDEX idx_files_movie ON media_files(movie_id);
CREATE INDEX idx_files_episode ON media_files(episode_id);

CREATE TABLE movies (
    id INTEGER PRIMARY KEY,
    tmdb_id INTEGER UNIQUE NOT NULL,
    title TEXT,
    original_title TEXT,
    year INTEGER,
    overview TEXT,
    runtime_min INTEGER,
    rating REAL,
    poster_file TEXT,                 -- file name relative to images/
    backdrop_file TEXT,
    meta_language TEXT NOT NULL,
    updated_at INTEGER
);

CREATE TABLE series (
    id INTEGER PRIMARY KEY,
    tmdb_id INTEGER UNIQUE NOT NULL,
    title TEXT,
    original_title TEXT,
    first_air_year INTEGER,
    last_air_year INTEGER,
    overview TEXT,
    poster_file TEXT,
    backdrop_file TEXT,
    meta_language TEXT NOT NULL,
    updated_at INTEGER
);

CREATE TABLE episodes (
    id INTEGER PRIMARY KEY,
    series_id INTEGER NOT NULL REFERENCES series(id) ON DELETE CASCADE,
    season INTEGER NOT NULL,
    episode INTEGER NOT NULL,
    title TEXT,
    overview TEXT,
    runtime_min INTEGER,
    still_file TEXT,
    UNIQUE (series_id, season, episode)
);

-- Genre names are in the interface language.
CREATE TABLE genres (
    tmdb_id INTEGER PRIMARY KEY,
    name TEXT NOT NULL
);
CREATE TABLE movie_genres (
    movie_id INTEGER REFERENCES movies(id) ON DELETE CASCADE,
    genre_id INTEGER REFERENCES genres(tmdb_id),
    PRIMARY KEY (movie_id, genre_id)
);
CREATE TABLE series_genres (
    series_id INTEGER REFERENCES series(id) ON DELETE CASCADE,
    genre_id INTEGER REFERENCES genres(tmdb_id),
    PRIMARY KEY (series_id, genre_id)
);

CREATE TABLE playback_state (
    file_id INTEGER PRIMARY KEY REFERENCES media_files(id) ON DELETE CASCADE,
    position_s REAL,                  -- NULL = no saved position
    duration_s REAL,
    watched INTEGER NOT NULL DEFAULT 0,
    watched_at INTEGER,
    last_played_at INTEGER,
    audio_track TEXT,                 -- "aid:<n>"
    subtitle_track TEXT,              -- "sid:<n>" | "ext:<external_subtitles.id>" | "off"
    sub_delay_ms INTEGER NOT NULL DEFAULT 0,
    hidden_from_continue INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE series_continue_hidden (
    series_id INTEGER PRIMARY KEY REFERENCES series(id) ON DELETE CASCADE,
    hidden_at INTEGER NOT NULL
);

CREATE TABLE external_subtitles (
    id INTEGER PRIMARY KEY,
    file_id INTEGER NOT NULL REFERENCES media_files(id) ON DELETE CASCADE,
    stored_path TEXT NOT NULL,        -- subtitles/<file_id>/<name> (copy converted to UTF-8)
    display_name TEXT,
    language TEXT,
    source TEXT NOT NULL CHECK (source IN ('file', 'opensubtitles')),
    provider_file_id TEXT,
    added_at INTEGER NOT NULL
);
-- Cascade deletes of media_files look rows up by file_id; without this index every deleted file scans the table.
CREATE INDEX idx_subtitles_file ON external_subtitles(file_id);
