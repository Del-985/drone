# Offline architecture review model

Review records describe synthetic diagnostic test results, not aircraft state. Draft, reviewed and archived are document review labels. Fixed-capacity lookup returns the first valid matching record; duplicate identifiers are not prohibited. No hardware execution, task scheduling, communications or control interfaces are implemented. Compile-time tests are included in the existing host smoke target.
