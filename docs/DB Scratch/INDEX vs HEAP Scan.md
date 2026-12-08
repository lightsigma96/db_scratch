Supporting parser for syntax of CREATE INDEX.

Supporting catalog to have index for table:
1. Catalog changes also have to be logged to WAL, log to wal then start building index.
	1. saved some space by compacting name and size in single unsigned long.
2. Log creation.

heap scan : 