/* Size and SHA-256 of factory files. Versions listed here were compared file by file with the firmware; any other version is
 * recognised by detect.h or refused. runHMI.sh with NavIgnore: 0 = made by detect.h from the unit's own file. */
enum { GAL_OTHER, GAL_0879, GAL_0883 };     /* which libautoreceiver, so which capture library for Android Auto */
static const struct known { const char *name; int driven, gal; uint32_t encode; struct pinned nav, cp, aa, hmi, hmi_ignore; } known[] = {
    {"MST2_EU_VW_P0879D STD2Nav (MU0879)", 1, GAL_0879, ENCODE_P0879D,
     {4902196u, "0156dacc5bc15d2a8084ea73d11e1e7c0803ad54a5bc7130e24dbbeeaae621b7"}, {644087u, "7a80632c766769f1cb635d805aac3a7543d301f8bdf6d4e37c2ee71d608c54c0"},
     {482967u, "797264def1eb4bc96d3b8adcb63d54c3344d50889f760a23e69b2bc574cb81e0"}, {12222u, "915877546533cbac2c254e13cbd3d3f0f0fc573b44f5e55317edf4a7afbe83d1"},
     {12222u, "dc3869640b93ba302c4dd11c1727cc5c86036a2bfb883fb3978120e71e849d54"}},
    {"MST2_EU_VW_P0867D STD2Nav (MU0867)", 0, GAL_0879, ENCODE_P0867D,
     {4901364u, "2c54b8cd68e419e6b6710bbcd0e2a3f23d04ce854fd342d6ba74450e5d535472"}, {644087u, "47e6cee2d78776ba5d23a20b6d9f688edf1dad2bd1633c234b4f084aaecf1a71"}, {482967u, "4fe64be44fc16a486f88d2a280e1b8b992a322ee32f6a4a34148cfc98676bde8"}, {12224u, "1bf357b1dde2741c41db7a9065585a2253436bd3e4a4f73a0c70061ff006d429"}, {0u, ""}},
    {"MST2_EU_VW_P0883D STD2Nav (MU0883)", 0, GAL_0883, ENCODE_P0879D,
     {4902196u, "1e67fd28cd12caade5c15ab2f05018efe8b8e96b5772640712301e806aabcd2c"}, {644087u, "21512e35ffd607d1bf86d2f67c2650783d51cf645ad040ebacf588280ee24315"},
     {482967u, "f94ece2d08656c13d657eef0bd493a62801317da8d9c993bd8d61ae63d2ab554"}, {12222u, "56e58d4a74960389cd72dd6e8de6132f0f3e18aad5d298a0adcb88dcad9d689c"}, {0u, ""}},
    {"MST2_EU_VW_P0891D STD2Nav (MU0891)", 0, GAL_0879, ENCODE_P0891D,
     {4901908u, "13fc493cb1593a5e24a0cd3142f863f9c4a146290d206805621e60e2e47ccb81"}, {644087u, "6ff4706a44d2d0ec11c7940c7fa72b57f8e946d682740eee7e4f3c6a6dd7e807"},
     {482967u, "1ee9e39f09666ad3bbac96b71ff84745f59b273efe2671ebd09b76a278821ba4"}, {12220u, "907b1d68a63796413d86a4cc6c2faf3bdeb027cca9cd56d6c1e6b8abe27ca807"}, {0u, ""}},
};
/* NavIgnore's jar, and the factory libraries the capture libraries were made for: libAirPlay* are the same files in P0867D, P0879D, P0883D and P0891D,
 * libautoreceiver is newer in P0883D */
static const struct pinned jar = {23733u, "115ed7618194157955e9bbd6061c2629951ae30c910a5636e4c3562d948c5984"};
static const struct pinned stock_airplay = {160384u, "ff1f00e43394c451c8578e4f7e237d0a58ebe9916a8d7b3e25e6132ff8392791"};
static const struct pinned stock_airplay_support = {671036u, "464877138ba69efe1e4c0818bcdf508717a8c07d5b8d022abad2d094f0acea82"};
static const struct pinned stock_gal[] = {{0u, ""}, {1621327u, "e14aa58d7867955d968d291fd43b941223fb5072ca7184d8885ef40f2323c92d"}, {1621766u, "55af83697d2eaefb076c3c4091b7c3a2f4ea0b2af0c9c12cef01f32969fb4333"}};
/* HMI versions whose five classes that NavIgnore replaces were compared: the same members and the same code as in the version it was made from */
static const char *const ignore_fits[] = {"H29.319.115", "H29.319.120", "H29.319.29.3", "H29.319.58"};
