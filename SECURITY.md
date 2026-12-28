# Security policy

OwnPlayer reads music files and artwork from anywhere, and answers from web services, so security
reports are very welcome.

## Reporting a vulnerability

Please **do not open a public issue.** Report it privately through
[GitHub's security advisories](https://github.com/seba2390/OwnPlayer/security/advisories/new) with:

- what an attacker can do, and under which conditions,
- steps or a file to reproduce it,
- the OwnPlayer version (or commit) and your OS.

Only the latest release receives security fixes.

## Scope

In scope: this repository, including how it reads files, talks to web services and starts ffmpeg,
curl and sqlite3. Report problems in Blood, its TLS and its standard library to
[Blood](https://github.com/anomalyco/blood/security). Blood is early pre-alpha and its
cryptography is unaudited. OwnPlayer has no accounts and sends only the names of artists, albums
and songs, a song's length, and its own name and address.
