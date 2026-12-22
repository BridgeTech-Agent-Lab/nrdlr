# NRDLR Firmware Hub identity

NRDLR uses the project prefix `FM-1_8312`. Development builds report
`FM-1_831200`. Release builds use the compact version encoding
`FM-1_8312MmPP`: one digit for major, one for minor, and two digits for the
patch. For example, v1.0.6 reports `FM-1_83121006`.

The compact form keeps the identity within Firmware Hub's documented
three-to-eight-digit limit after `FM-1_` while preserving the release version
needed for Hub verification. The prefix is outside the Firmware Hub's
reserved `FM-1_72\d{6}` RemoteFM1 range. CI applies this encoding to the pinned
fm1-base packager before building; runtime behavior is unchanged.
