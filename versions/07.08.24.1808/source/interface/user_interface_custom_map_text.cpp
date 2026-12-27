/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_custom_map_text.h"

/* The names of this file and of its functions are ours: the program has no assertion here. The object stands between those of
screen_network_transition_progress.cpp and screen_game_details.cpp. */

/* ---------- globals */

static wchar_t const *custom_map_member_content_disabled_text[k_language_count] =
{
	L"Member content is disabled, this must be changed in the Guide through the Privacy Settings if you wish to download such content.",
	L"\x30e1\x30f3\x30d0\x30fc\x304c\x4f5c\x6210\x3057\x305f\x30b3\x30f3\x30c6\x30f3\x30c4\x3092\x30c0\x30a6\x30f3\x30ed\x30fc\x30c9\x3067\x304d\x307e\x305b\x3093\x3002\x30c0\x30a6\x30f3\x30ed\x30fc\x30c9\x3059\x308b\x306b\x306f\x3001[\x30d7\x30e9\x30a4\x30d0\x30b7\x30fc\x306e\x8a2d\x5b9a] \x304b\x3089\x3001\x8a2d\x5b9a\x5185\x5bb9\x3092\x5909\x66f4\x3057\x3066\x304f\x3060\x3055\x3044\x3002",
	L"Mitglieder-Inhalt ist deaktiviert. Sie m\xfcssen die Privatsph\xe4re-Einstellungen im Guide \xe4ndern, wenn Sie solche Inhalte herunterladen m\xf6" L"chten.",
	L"Le contenu des membres est d\xe9sactiv\xe9. Si vous souhaitez t\xe9l\xe9" L"charger ce contenu, modifiez les Param\xe8tres de confidentialit\xe9 dans le Guide.",
	L"El contenido creado por los miembros est\xe1 deshabilitado. Si deseas descargar este tipo de contenido, tendr\xe1s que cambiar la Privacidad en la Gu\xed" L"a.",
	L"I contenuti dei membri sono stati disabilitati. Se hai intenzione di scaricare questo contenuto, \xe8 necessario cambiare l'impostazione all'interno della Guida utilizzando le impostazioni della privacy.",
	L"\xd68c\xc6d0 \xcf58\xd150\xce20\xb97c \xc0ac\xc6a9\xd560 \xc218 \xc5c6\xc2b5\xb2c8\xb2e4. \xcf58\xd150\xce20\xb97c \xb2e4\xc6b4\xb85c\xb4dc\xd558\xb824\xba74 \xac00\xc774\xb4dc\xc5d0\xc11c \xd30c\xd2f0 \xacf5\xac1c \xc124\xc815\xc744 \xbcc0\xacbd\xd574\xc57c \xd569\xb2c8\xb2e4.",
	L"\x73a9\x5bb6\x81ea\x8a02\x5167\x5bb9\x8a2d\x5b9a\x5df2\x95dc\x9589\xff0c\x82e5\x8981\x8b8a\x66f4\x8a2d\x5b9a\xff0c\x5fc5\x9808\x900f\x904e\x5feb\x986f\x529f\x80fd\x8868\x4e2d\x7684\x96b1\x79c1\x8a2d\x5b9a\x3002",
	L"Member content is disabled, this must be changed in the Guide through the Privacy Settings if you wish to download such content."
};

static wchar_t const *custom_map_respect_rights_text[k_language_count] =
{
	L"Respect the Rights of Others:  By making this custom map available, you acknowledge that you are solely responsible for its content.  You agree that you have all necessary rights to make this content publicly available and that it complies with all applicable laws and does not violate the rights of any person or entity.",
	L"\x4ed6\x8005\x306e\x6a29\x5229\x306e\x4fdd\x8b77: \x3053\x306e\x30ab\x30b9\x30bf\x30e0 \x30de\x30c3\x30d7\x3092\x516c\x958b\x3059\x308b\x3053\x3068\x306b\x3088\x308a\x3001\x304a\x5ba2\x69d8\x306f\x3053\x306e\x30b3\x30f3\x30c6\x30f3\x30c4\x306b\x5bfe\x3059\x308b\x3059\x3079\x3066\x306e\x8cac\x4efb\x3092\x8ca0\x3046\x3082\x306e\x3068\x3057\x307e\x3059\x3002\x307e\x305f\x3001\x304a\x5ba2\x69d8\x304c\x3053\x306e\x30b3\x30f3\x30c6\x30f3\x30c4\x3092\x516c\x958b\x3059\x308b\x306e\x306b\x5fc5\x8981\x306a\x6a29\x5229\x3092\x6301\x3063\x3066\x304a\x308a\x3001\x3059\x3079\x3066\x306e\x9069\x7528\x6cd5\x898f\x3092\x9075\x5b88\x3057\x3066\x3044\x308b\x3053\x3068\x3001\x4ed6\x8005\x306e\x6a29\x5229\x3092\x4fb5\x5bb3\x3057\x3066\x3044\x306a\x3044\x3053\x3068\x306b\x540c\x610f\x3059\x308b\x3082\x306e\x3068\x3057\x307e\x3059\x3002",
	L"Respektieren Sie die Rechte anderer: Indem Sie diese eigene Karte zur Verf\xfcgung stellen, best\xe4tigen Sie, dass Sie allein f\xfcr deren Inhalt verantwortlich sind. Sie best\xe4tigen, dass Sie \xfc" L"ber alle n\xf6tigen Rechte verf\xfcgen, um diesen Inhalt \xf6" L"ffentlich zug\xe4nglich zu machen, dass er in \xdc" L"bereinstimmung mit allen geltenden Gesetzen ist und dass keine Rechte von Personen und Firmen verletzt werden.",
	L"Respectez les droits d\x2019" L"autrui : en distribuant cette carte personnalis\xe9" L"e, vous reconnaissez \xeatre seul responsable de son contenu. Vous certifiez disposer de tous les droits n\xe9" L"cessaires pour distribuer publiquement cette carte ; vous certifiez \xe9galement qu'elle est conforme \xe0 toutes les lois en vigueur et qu'elle ne contrevient pas aux droits d'une autre personne physique ou morale.",
	L"Respeta a los dem\xe1s: al publicar este mapa, admites ser el \xfanico responsable de su contenido.  Admites tener todos los derechos necesarios para publicar este contenido, que respeta todas las leyes aplicables y que no viola los derechos de ninguna persona o entidad.",
	L"Rispetta i diritti altrui: mettendo a disposizione questa mappa personalizzata, accetti di essere identificato come unico e solo responsabile per i suoi contenuti. Riconosci altres\xec di essere consapevole di disporre di tutti i diritti necessari per rendere tali contenuti disponibili al pubblico e dichiari che questi ultimi sono conformi a tutte le leggi in vigore e che essi non violano in alcun modo i diritti di persone o entit\xe0.",
	L"\xb2e4\xb978 \xc0ac\xc6a9\xc790\xc758 \xad8c\xb9ac \xc874\xc911: \xc0ac\xc6a9\xc790\xac00 \xc81c\xc791\xd55c \xc9c0\xb3c4\xc758 \xc0ac\xc6a9\xc744 \xac00\xb2a5\xd558\xac8c \xc124\xc815\xd558\xba74 \xcf58\xd150\xce20\xc5d0 \xb300\xd55c \xbaa8\xb4e0 \xcc45\xc784\xc774 \xd68c\xc6d0\xb2d8\xc5d0\xac8c \xc788\xb2e4\xb294 \xac83\xc744 \xc778\xc815\xd558\xb294 \xac83\xc785\xb2c8\xb2e4. \xcf58\xd150\xce20\xb97c \xc77c\xbc18\xc5d0 \xacf5\xac1c\xd558\xb294 \xb370 \xd544\xc694\xd55c \xbaa8\xb4e0 \xad8c\xb9ac\xb97c \xac00\xc9c0\xba70 \xc801\xc6a9\xb418\xb294 \xbaa8\xb4e0 \xbc95\xc744 \xc900\xc218\xd558\xba70 \xb2e4\xb978 \xc0ac\xb78c\xc758 \xad8c\xb9ac\xb97c \xce68\xd574\xd558\xc9c0 \xc54a\xc744 \xac83\xc5d0 \xb3d9\xc758\xd558\xb294 \xac83\xc785\xb2c8\xb2e4.",
	L"\x5c0a\x91cd\x4ed6\x4eba\x7684\x6b0a\x5229\xff1a\x85c9\x7531\x63d0\x4f9b\x6b64\x81ea\x8a02\x5730\x5716\xff0c\x60a8\x5c07\x70ba\x6b64\x5730\x5716\x5167\x5bb9\x8ca0\x5168\x8cac\xff0c\x540c\x6642\x60a8\x4e5f\x540c\x610f\x6b64\x5730\x5716\x5167\x5bb9\x6c92\x6709\x4fb5\x72af\x4ed6\x4eba\x6216\x500b\x9ad4\x7684\x6b0a\x5229\xff0c\x60a8\x4e5f\x7528\x6709\x6b64\x5167\x5bb9\x6240\x6709\x516c\x958b\x7684\x6b0a\x5229\x3002",
	L"Respeite os Diretos dos Outros:  Ao disponibilizar este mapa personalizado, voc\xea admite ser exclusivamente respons\xe1vel pelo seu conte\xfa" L"do.  Voc\xea concorda ter todos os direitos necess\xe1rios para tornar este conte\xfa" L"do publicamente dispon\xedvel e que ele cumpre com todas as leis pertinentes e n\xe3o viola os direitos de qualquer pessoa ou entidade."
};

static wchar_t const *custom_map_block_member_content_text[k_language_count] =
{
	L"If you wish to prevent downloadable content in future game sessions you may use the Privacy Settings to block all Member content.",
	L"\x30c0\x30a6\x30f3\x30ed\x30fc\x30c9 \x30b3\x30f3\x30c6\x30f3\x30c4\x3092\x4eca\x5f8c\x3082\x53d7\x4fe1\x3057\x306a\x3044\x5834\x5408\x306f\x3001[\x30d7\x30e9\x30a4\x30d0\x30b7\x30fc\x306e\x8a2d\x5b9a] \x306b\x3088\x3063\x3066\x3001\x30e1\x30f3\x30d0\x30fc\x304c\x4f5c\x6210\x3057\x305f\x30b3\x30f3\x30c6\x30f3\x30c4\x3092\x3059\x3079\x3066\x30d6\x30ed\x30c3\x30af\x3059\x308b\x3053\x3068\x304c\x3067\x304d\x307e\x3059\x3002",
	L"Wenn Sie in zuk\xfcnftigen Spielesitzungen herunterladbare Inhalte meiden m\xf6" L"chten, k\xf6nnen Sie die Privatsph\xe4re-Einstellungen verwenden, um alle Mitglieder-Inhalte zu blockieren.",
	L"Si vous souhaitez \xe0 l'avenir refuser tout contenu t\xe9l\xe9" L"chargeable dans vos sessions, vous pouvez utiliser les Param\xe8tres de confidentialit\xe9 pour bloquer le contenu des membres.",
	L"Si deseas evitar la descarga de contenido en partidas futuras, puedes usar la Privacidad para bloquear todo el contenido creado por los miembros.",
	L"Se intendi disabilitare i contenuti scaricabili per le future sessioni di gioco, puoi farlo utilizzando le impostazioni della privacy per bloccare tutti i contenuti dei membri.",
	L"\xac8c\xc784 \xc138\xc158\xc5d0\xc11c \xb2e4\xc6b4\xb85c\xb4dc \xcf58\xd150\xce20\xb97c \xc0ac\xc6a9\xd558\xc9c0 \xc54a\xc73c\xb824\xba74 \xd30c\xd2f0 \xacf5\xac1c \xc124\xc815\xc5d0\xc11c \xd68c\xc6d0 \xcf58\xd150\xce20 \xc0ac\xc6a9\xc744 \xcc28\xb2e8\xd560 \xc218 \xc788\xc2b5\xb2c8\xb2e4.",
	L"\x4f60\x53ef\x4ee5\x4f7f\x7528\x96b1\x79c1\x8a2d\x5b9a\xff0c\x4f86\x7981\x6b62\x4e0b\x8f09\x5176\x4ed6\x73a9\x5bb6\x81ea\x8a02\x7684\x5167\x5bb9\x3002",
	L"If you wish to prevent downloadable content in future game sessions you may use the Privacy Settings to block all Member content."
};

static wchar_t const *custom_map_download_confirmation_text[k_language_count] =
{
	L"NOTE:  A user created map is required to play this game. If you choose to download this map, you will receive it from %s.  Note that Microsoft is not responsible for the distribution or content of this map.  Do you want to play in this game and download this map provided by %s?",
	L"\x6ce8\x610f: \x3053\x306e\x30b2\x30fc\x30e0\x3092\x30d7\x30ec\x30a4\x3059\x308b\x306b\x306f\x3001\x4ed6\x306e\x30e1\x30f3\x30d0\x30fc\x304c\x4f5c\x6210\x3057\x305f\x30de\x30c3\x30d7\x304c\x5fc5\x8981\x3067\x3059\x3002\x30de\x30c3\x30d7\x306e\x30c0\x30a6\x30f3\x30ed\x30fc\x30c9\x3092\x9078\x629e\x3059\x308b\x3068\x3001%s \x304b\x3089\x30d5\x30a1\x30a4\x30eb\x3092\x53d7\x4fe1\x3057\x307e\x3059\x3002Microsoft \x306f\x3001\x3053\x306e\x30de\x30c3\x30d7\x306e\x5185\x5bb9\x3084\x914d\x5e03\x306b\x95a2\x3057\x3066\x8cac\x4efb\x3092\x8ca0\x3044\x307e\x305b\x3093\x3002%s \x304b\x3089\x63d0\x4f9b\x3055\x308c\x308b\x30de\x30c3\x30d7\x3092\x30c0\x30a6\x30f3\x30ed\x30fc\x30c9\x3057\x3066\x3001\x3053\x306e\x30b2\x30fc\x30e0\x3092\x30d7\x30ec\x30a4\x3057\x307e\x3059\x304b?",
	L"HINWEIS: Um dieses Spiel zu spielen, wird eine von Benutzern erstellte Karte ben\xf6tigt. Wenn Sie diese Karte herunterladen wollen, erhalten Sie sie von %s. Beachten Sie, dass Microsoft nicht f\xfcr die Weitergabe oder den Inhalt dieser Karte verantwortlich ist. M\xf6" L"chten Sie dieses Spiel spielen und die von %s zur Verf\xfcgung gestellte Karte herunterladen?",
	L"REMARQUE : cette partie n\xe9" L"cessite une carte cr\xe9\xe9" L"e par un utilisateur. Si vous choisissez de t\xe9l\xe9" L"charger cette carte, %s vous la transmettra. Veuillez noter que Microsoft d\xe9" L"cline toute responsabilit\xe9 li\xe9" L"e \xe0 la distribution et au contenu de cette carte. Voulez-vous rejoindre cette partie et t\xe9l\xe9" L"charger la carte fournie par %s?",
	L"NOTA:  para jugar a esta partida se necesita un mapa creado por el usuario. Si eliges descargar este mapa, lo recibir\xe1s de %s.  Recuerda que Microsoft no es responsable de la distribuci\xf3n ni del contenido de este mapa.  \xbf" L"Deseas jugar en esta partida y descargar el mapa proporcionado por %s?",
	L"NOTA: per giocare questa partita \xe8 richiesta una mappa creata da un utente. Se decidi di scaricare questa mappa, ti verr\xe0 inviata da %s.  Microsoft non \xe8 responsabile della distribuzione o del contenuto di questa mappa. Vuoi giocare questa partita e scaricare la mappa fornita da %s?",
	L"\xcc38\xace0: \xc774 \xac8c\xc784\xc744 \xc990\xae30\xb824\xba74 \xc0ac\xc6a9\xc790\xac00 \xc81c\xc791\xd55c \xc9c0\xb3c4\xac00 \xd544\xc694\xd569\xb2c8\xb2e4. \xc9c0\xb3c4 \xb2e4\xc6b4\xb85c\xb4dc\xb97c \xc120\xd0dd\xd558\xba74 %s \xb2d8\xc73c\xb85c\xbd80\xd130 \xc9c0\xb3c4\xb97c \xbc1b\xac8c \xb429\xb2c8\xb2e4. Microsoft\xb294 \xc9c0\xb3c4\xc758 \xb0b4\xc6a9\xc774\xb098 \xc9c0\xb3c4\xc758 \xbc30\xd3ec\xc5d0 \xb300\xd574 \xcc45\xc784\xc744 \xc9c0\xc9c0 \xc54a\xc2b5\xb2c8\xb2e4. %s \xb2d8\xc774 \xc81c\xacf5\xd558\xb294 \xc9c0\xb3c4\xb97c \xb2e4\xc6b4\xb85c\xb4dc\xd558\xace0 \xac8c\xc784\xc5d0 \xcc38\xac00\xd558\xc2dc\xaca0\xc2b5\xb2c8\xae4c?",
	L"\x6ce8\x610f\xff1a\x9700\x4f7f\x7528\x73a9\x5bb6\x81ea\x8a02\x5730\x5716\x624d\x80fd\x73a9\x6b64\x904a\x6232\xff0c\x82e5\x9078\x64c7\x4e0b\x8f09\x6b64\x5730\x5716\xff0c\x6a94\x6848\x4f86\x81ea %s\x3002Microsoft \x5c0d\x6b64\x5730\x5716\x4e4b\x5167\x5bb9\x53ca\x767c\x4f48\x5c07\x4e0d\x8ca0\x8cac\x4efb\xff0c\x78ba\x5b9a\x8981\x4e0b\x8f09 %s \x63d0\x4f9b\x7684\x5730\x5716\xff1f",
	L"NOTA:  \xc9 preciso um mapa criado pelo usu\xe1rio para jogar aqui. Se voc\xea escolher fazer download desse mapa, voc\xea o receber\xe1 de %s. Observe que Microsoft n\xe3o se responsabiliza pela distribui\xe7\xe3o ou conte\xfa" L"do desse mapa. Voc\xea quer jogar aqui e fazer download desse mapa fornecido por %s?"
};

static wchar_t const *custom_map_download_progress_text[k_language_count] =
{
	L"You are receiving the map from %s. Please wait...%i%%",
	L"%s \x304b\x3089\x30de\x30c3\x30d7\x3092\x53d7\x4fe1\x3057\x3066\x3044\x307e\x3059\x3002\x3057\x3070\x3089\x304f\x304a\x5f85\x3061\x4e0b\x3055\x3044...%i%%",
	L"Sie erhalten die Karte von %s. Bitte warten ...%i%%",
	L"%s vous transmet la carte. Veuillez patienter...%i%%",
	L"Est\xe1s recibiendo el mapa de %s. Espera, por favor...%i%%",
	L"%s ti sta inviando la mappa. Attendere...%i%%",
	L"%s \xb2d8\xc73c\xb85c\xbd80\xd130 \xc9c0\xb3c4\xb97c \xbc1b\xb294 \xc911\xc785\xb2c8\xb2e4. \xc7a0\xc2dc\xb9cc \xae30\xb2e4\xb824 \xc8fc\xc2ed\xc2dc\xc624...%i%%",
	L"\x6b63\x5f9e %s \x4e0b\x8f09\x5730\x5716\xff0c\x8acb\x7a0d\x5f85...%i%%",
	L"Se estiver recebendo o mapa de %s, por favor, aguarde...%i%%"
};

/* ---------- code */

wchar_t const *custom_map_get_member_content_disabled_text(void)
{
	return custom_map_member_content_disabled_text[get_current_language()];
}

wchar_t const *custom_map_get_block_member_content_text(void)
{
	return custom_map_block_member_content_text[get_current_language()];
}

wchar_t const *custom_map_get_download_progress_text(void)
{
	return custom_map_download_progress_text[get_current_language()];
}

wchar_t const *custom_map_get_download_confirmation_text(void)
{
	return custom_map_download_confirmation_text[get_current_language()];
}

wchar_t const *custom_map_get_respect_rights_text(void)
{
	return custom_map_respect_rights_text[get_current_language()];
}
