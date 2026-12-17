# Wallet ownership proof

Keep v1 read-only. A watched address identifies public data and does not
prove that the user controls that address. The UI must not imply ownership.

TON Connect proof would require a hosted manifest, a bridge, an unpredictable
single-use challenge, domain and expiry validation, and a trusted verifier.
The portfolio and local alerts do not need that infrastructure.
Revisit only for a feature that explicitly requires verified ownership.
Do not request a seed phrase, private key or transfer to establish ownership.
