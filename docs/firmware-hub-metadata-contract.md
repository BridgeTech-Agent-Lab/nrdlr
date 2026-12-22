# Firmware Hub metadata contract

`fmhub.json` is a strict public metadata interface. It must contain only the
fields documented by the Firmware Hub:

`what`, `displayname`, `author`, `kinds`, `video`, `devices`, `play`,
`editor`, `cheat`, `image`, `color`, `sounds`, `verify`, and `smk37`.

For a new submission, `what`, `kinds`, and the Hub-issued `verify` value are
required. `what` is plain English, 300 characters or fewer. `kinds` uses the
Hub's documented values. URLs use `https://`. Images are repository files,
square, 240–1024 pixels, and no larger than 300 KB. Our products use only
`synth` or `other` for `kinds` until another value is separately validated.
The repository `LICENSE`
file declares the software license; `license` is not a valid `fmhub.json`
field and must never be added.

The machine-checkable form of this contract is
`tools/check_fmhub_metadata.py`, and the native build runs it before packaging.
The source for this contract is the Firmware Hub's current submission and
knowledge-base documentation.
