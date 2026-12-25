# Experimental kernel architecture

Version 0.3.0-dev. Scope: isolated host-side models and diagnostic interfaces. No physical flight integration.

Directories separate architecture abstractions, platform abstractions, kernel models, memory models, diagnostics, tests and public interfaces. Shared portable utilities remain under shared/include. Manufacturer boot firmware is a reference only; compatibility is unverified.

Interface specifications must document ownership, input validity, error reporting and test coverage before implementation. No operational flight services are included.
