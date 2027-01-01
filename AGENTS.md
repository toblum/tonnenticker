# Tonnenticker

Umfang und Verhalten stehen in `docs/planung.md`, Aufbau, Build und Tests in `docs/entwicklung.md`. `README.md`, `docs/hilfe.md` und `docs/datenschutz.md` richten sich an Nutzer und müssen zum Verhalten passen.

## Datenschutz

Das Repository wird öffentlich, Issues eingeschlossen. Niemals echte Adressen, WLAN-Daten, API-Keys, MAC-Adressen oder private E-Mail-Adressen in Dateien, Commits, Issues oder Screenshots schreiben. Für Tests und Beispiele öffentliche Adressen verwenden, zum Beispiel von Rathäusern. Commits verwenden die GitHub-Noreply-Adresse. Die Hooks müssen aktiv sein: `git config core.hooksPath .githooks`.

## Sprache

Dokumentation und Issues auf Deutsch, Code und Kommentare auf Englisch. Die englischen Begriffe für den Code stehen in `GLOSSARY.md`.

## Agent skills

### Issue tracker

GitHub Issues in `toblum/tonnenticker`, über die `gh`-CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

Die fünf Standardlabels. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` und `docs/adr/` im Wurzelverzeichnis. See `docs/agents/domain.md`.
