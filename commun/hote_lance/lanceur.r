/* lanceur.r - les ressources du lanceur. Les textes, en clair :
 *   1  can start nothing here: it needs ShapeShiftShaver or Basilisk II, with its list of programs.
 *   2  is not in the list of programs of this computer.
 *   3  is in the list, but this computer could not start it. The emulator's journal says why.
 *   4  asked the Finder to shut down, and it refused. Use the Special menu: the session will then change.
 *   1  ne peut rien lancer ici : il faut ShapeShiftShaver ou Basilisk II, avec leur liste de programmes.
 *   2  n'est pas dans la liste des programmes de cet ordinateur.
 *   3  est dans la liste, mais cet ordinateur n'a pas pu le lancer. Le journal de l'émulateur dit pourquoi.
 *   4  a demandé au Finder d'éteindre, et il a refusé. Passez par le menu Spécial : la session changera ensuite.
 * ^0 : son nom, mis devant. L'icône vient de outils/lanceur.py. */
#include "Processes.r"
#include "Dialogs.r"
#include "MacTypes.r"

resource 'SIZE' (-1) {
	reserved, ignoreSuspendResumeEvents, reserved, cannotBackground, needsActivateOnFGSwitch, backgroundAndForeground,
	dontGetFrontClicks, ignoreChildDiedEvents, is32BitCompatible, isHighLevelEventAware, onlyLocalHLEvents,
	notStationeryAware, dontUseTextEditServices, reserved, reserved, reserved,
	128 * 1024, 128 * 1024
};
resource 'ALRT' (128) { {60, 60, 190, 440}, 128, { OK, visible, silent, OK, visible, silent, OK, visible, silent, OK, visible, silent }, alertPositionMainScreen };
resource 'DITL' (128) { {
	{98, 308, 118, 368}, Button { enabled, "OK" };
	{12, 74, 90, 368}, StaticText { disabled, "^0 ^1" }
} };
data 'STR#' (128) {
	$"00045C63616E207374617274206E6F7468696E6720686572653A206974206E65"
	$"6564732053686170655368696674536861766572206F7220426173696C69736B"
	$"2049492C207769746820697473206C697374206F662070726F6772616D732E30"
	$"6973206E6F7420696E20746865206C697374206F662070726F6772616D73206F"
	$"66207468697320636F6D70757465722E56697320696E20746865206C6973742C"
	$"20627574207468697320636F6D707574657220636F756C64206E6F7420737461"
	$"72742069742E2054686520656D756C61746F722773206A6F75726E616C207361"
	$"7973207768792E6261736B6564207468652046696E64657220746F2073687574"
	$"20646F776E2C20616E6420697420726566757365642E20557365207468652053"
	$"70656369616C206D656E753A207468652073657373696F6E2077696C6C207468"
	$"656E206368616E67652E"
};
data 'STR#' (129) {
	$"0004616E652070657574207269656E206C616E63657220696369203A20696C20"
	$"666175742053686170655368696674536861766572206F7520426173696C6973"
	$"6B2049492C2061766563206C657572206C697374652064652070726F6772616D"
	$"6D65732E396E27657374207061732064616E73206C61206C6973746520646573"
	$"2070726F6772616D6D657320646520636574206F7264696E61746575722E6465"
	$"73742064616E73206C61206C697374652C206D61697320636574206F7264696E"
	$"6174657572206E276120706173207075206C65206C616E6365722E204C65206A"
	$"6F75726E616C206465206C278E6D756C61746575722064697420706F75727175"
	$"6F692E69612064656D616E648E2061752046696E6465722064278E7465696E64"
	$"72652C20657420696C20612072656675738E2E2050617373657A20706172206C"
	$"65206D656E752053708E6369616C203A206C612073657373696F6E206368616E"
	$"6765726120656E73756974652E"
};
