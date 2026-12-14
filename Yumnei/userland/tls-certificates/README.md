# Yumnei TLS certificates

`tools/import_ca_bundle.py` validates each PEM certificate with OpenSSL and
creates a `tls-certificates` YPKG recipe from a user-supplied CA bundle.

Only publish a bundle after reviewing its upstream provenance, release,
license, and update cadence. The repository does not silently trust the host
machine's certificate store. Native TLS clients must load the installed
Yumnei bundle and verify certificate chains and hostnames.
