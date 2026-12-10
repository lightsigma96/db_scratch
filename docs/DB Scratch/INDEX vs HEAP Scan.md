Supporting parser for syntax of CREATE INDEX.

Supporting catalog to have index for table:
1. Catalog changes also have to be logged to WAL, log to wal then start building index.
	1. saved some space by compacting name and size in single unsigned long.
2. Log creation.

Index Scan plan:
1. Operator should scan internal nodes till it hits the correct leaf page, till then this will return internals nodes.
2. Once leaf node hit, internal rid will be returned by the operator.
3. It should be ensured by the planner to check for internal node and leaf node, operator returns one tuple each call as it is volcano iterator model.
	1. to define : struct to be returned or update ScanResult
heap scan : 