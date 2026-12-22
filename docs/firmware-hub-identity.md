# NRDLR Firmware Hub identity

NRDLR uses the project prefix `FM-1_7267`. Development builds report
`FM-1_726700`. Release builds use the compact version encoding
`FM-1_7267M m PP`: one digit for major, one for minor, and two digits for the
patch. For example, v1.0.6 reports `FM-1_72671006`.

The compact form keeps the identity within Firmware Hub's documented
three-to-eight-digit limit after `FM-1_` while preserving the release version
needed for Hub verification. CI applies this encoding to the pinned
fm1-base packager before building; runtime behavior is unchanged.
