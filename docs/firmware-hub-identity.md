# NRDLR Firmware Hub identity

NRDLR uses the project prefix `FM-1_7267`. Development builds report
`FM-1_726700`. Release builds use the compact version encoding
`FM-1_7267M m PP`: one digit for major, one for minor, and two digits for the
patch. For example, v1.0.5 reports `FM-1_72671005`.

The compact form keeps the identity within Firmware Hub's documented
three-to-eight-digit limit after `FM-1_` while preserving the release version
needed for Hub verification.
