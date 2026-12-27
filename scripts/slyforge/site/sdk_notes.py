"""Source reading notes. These do not assert tested host operations or grants."""

from sdk_headers import text


# Keyed by fully scoped names. Match only functions without a catalog binding.
NOTES = {
    'sly::command::request': text(
        'Packs the input size and a ticket-sized output for sly_mod_command. Use a typed wrapper to select its opcode.',
        'Geeft de invoergrootte en ruimte voor een ticket door aan sly_mod_command. Laat een getypeerde functie de opdrachtcode kiezen.'),
    'sly::save::key': text(
        'Copies a string literal, including its terminator, into a 32-byte key. Use lowercase letters, digits, hyphens or underscores.',
        'Kopieert een vaste tekst inclusief afsluitende nul naar een sleutel van 32 bytes. Gebruik kleine letters, cijfers, streepjes of underscores.'),
    'sly::debug::copyName': text(
        'Checks the compile-time array sizes before copying a source, function or watch name.',
        'Controleert bij compilatie of de naam van een bronbestand, functie of variabele in het doelveld past.'),
    'sly::debug::watch': text(
        'Builds a Watch record for an int, unsigned, float or bool. SLY_WATCH supplies the variable name.',
        'Maakt een Watch voor een int, unsigned, float of bool. SLY_WATCH vult de naam van de variabele in.'),
    'sly::language::Catalog::Catalog': text(
        'Stores references to the translation rows and fallback locale. Keep both alive for the lifetime of the catalog.',
        'Bewaart verwijzingen naar de vertalingen en de standaardtaal. Bewaar beide zolang de catalogus in gebruik is.'),
    'slyforge::ui::Document::Document': text(
        'Wraps a Widget array and infers its length. Keep the array accessible when calling show.',
        'Verwijst naar een reeks Widget-elementen en bepaalt de lengte. Houd de reeks beschikbaar wanneer je show aanroept.'),
    'slyforge::ui::forget': text(
        'Clears the local mounted and focused flags without calling the host. Use it during SLY_WORLD_UNLOADING.',
        'Wist lokaal de vlaggen voor weergave en focus zonder de host aan te roepen. Gebruik dit tijdens SLY_WORLD_UNLOADING.'),
    'sly::level::inspect': text(
        'Requests State for a level handle. Inspect loadedMask, checkpoint and revision after a successful read.',
        'Vraagt de State van een level op. Lees loadedMask, checkpoint en revision na een geslaagde oproep.'),
    'sly::level::request': text(
        'Packages a level handle, index and value. The named level helpers supply the operation code and field meanings.',
        'Bundelt een levelhandle, index en waarde. De specifieke levelfuncties kiezen de opdrachtcode en vullen de velden in.'),
    'sly::spatial::query': text(
        'Sends a fixed-size request and supplies the size of the expected reply. Prefer the matching spatial helper.',
        'Stuurt een verzoek met vaste afmetingen en vermeldt de verwachte antwoordgrootte. Kies bij voorkeur de bijbehorende ruimtelijke functie.'),
    'sly::entity::setPose': text(
        'Queues a scene placement for an existing entity. NPC Arena uses this to tilt an actor. Track the returned ticket.',
        'Vraagt een nieuwe houding voor een bestaand scèneobject aan. NPC Arena kantelt hiermee een personage. Volg het teruggegeven ticket.'),
    'sly::entity::getPose': text(
        'Requests the scene pose of an entity. Check SLY_OK before reading position and degrees.',
        'Vraagt de houding van een scèneobject op. Controleer SLY_OK voordat je position en degrees leest.'),
    'sly::render::releaseLayer': text(
        'Queues release of a layer lease. Keep the release ticket separate from the lease being released.',
        'Zet het vrijgeven van een laag in de wachtrij. Bewaar het nieuwe ticket apart van de handle die je vrijgeeft.'),
    'sly::gameplay::read': text(
        'Supplies a handle and the expected record size to the host. The state helpers choose the correct record type.',
        'Geeft een handle en de verwachte gegevensgrootte door aan de host. De specifieke statusfuncties kiezen het juiste gegevenstype.'),
    'sly::interaction::getState': text(
        'Requests the prompt’s focus flag and activation count. Compare the count between successful updates.',
        'Vraagt de focus en het aantal activeringen van een melding op. Vergelijk de teller tussen geslaagde updates.'),
    'sly::damage::getHealth': text(
        'Requests remaining health and the last damage category for the supplied target handle.',
        'Vraagt de resterende levenspunten en de laatste schadecategorie van het gekozen doelwit op.'),
    'sly::ai::getProgress': text(
        'Reads a route’s state, next point, total count and status. Distinguish Arrived from Blocked.',
        'Leest de routestatus, het volgende punt, het totale aantal punten en de statuscode. Controleer of de toestand Arrived of Blocked is.'),
    'sly::mission::getState': text(
        'Requests the current task, completion and failure masks, required tasks and outcome for a mission.',
        'Vraagt de actieve taak, de bitmaskers voor geslaagde, mislukte en vereiste taken en de missie-uitkomst op.'),
    'sly::npc::update': text(
        'This template takes an explicit host. It checks pending tickets and health before advancing one agent. The wasm32 overload supplies the guest host.',
        'Deze template ontvangt een expliciete host. Ze controleert lopende tickets en levenspunten voordat één personage verdergaat. De wasm32-versie levert zelf de host.'),
    'sly::boss::update': text(
        'The explicit-host template validates phase thresholds and runs one turn. The wasm32 overload supplies the guest host.',
        'De template met expliciete host controleert de fasedrempels en voert één beurt uit. De wasm32-versie levert zelf de host.'),
    'sly::audio::getState': text(
        'Requests playback time, bus, looping, left and right channel values and fade time for a voice.',
        'Vraagt afspeeltijd, audiokanaal, herhaling, linker- en rechterwaarde en resterende uitsterftijd van een geluid op.'),
    'sly::dialogue::getState': text(
        'Requests the current dialogue node, highlight, choice and active flag for a session.',
        'Vraagt het huidige dialoogknooppunt, de markering, keuze en actieve toestand van het gesprek op.'),
    'sly::timeline::getState': text(
        'Requests the active key, event mask, outcome and playback time for a sequence.',
        'Vraagt het actieve tijdpunt, de gebeurtenisbits, uitkomst en afspeeltijd van een reeks op.'),
    'command': text(
        'Passes byte slices to sly_mod_command. Each input and output slice is limited to 1,024 bytes by this wrapper.',
        'Geeft bytereeksen door aan sly_mod_command. Deze functie begrenst zowel invoer als uitvoer tot 1024 bytes.'),
    'log': text(
        'Passes a string and its byte length to sly_runtime_log. Check the returned integer status.',
        'Geeft een tekst en de lengte in bytes door aan sly_runtime_log. Controleer de teruggegeven statuscode.'),
    'entity_state': text(
        'Returns Result<EntityState, i32> from a controlled entity handle. Check ENTITY_HAS_VELOCITY before using velocity.',
        'Geeft Result<EntityState, i32> voor het bestuurde object. Controleer ENTITY_HAS_VELOCITY voordat je velocity gebruikt.'),
    'player_entity': text(
        'Returns the current player handle as a Result. Refresh it before reading a newly controlled actor.',
        'Geeft de huidige spelerhandle als Result. Vraag een nieuwe handle op als de speler van personage wisselt.'),
    'position': text(
        'Wraps sly_entity_get_position and returns a Vec3 on success.',
        'Roept sly_entity_get_position aan en geeft bij succes een Vec3 terug.'),
    'gadget_state': text(
        'Pass the item ID for the active edition to read ownership, slot masks and accepted_serial.',
        'Gebruik de item-ID van de actieve editie voor bezit, knopmaskers en accepted_serial.'),
    'call': text(
        'Checks the provider ID length before sending a method and value. The response is a signed 32-bit Result value.',
        'Controleert de lengte van de aanbieder-ID en stuurt een methode en waarde. Bij succes bevat Result een getal van 32 bits met teken.'),
    'camera::state': text(
        'Reads a CameraView through sly_camera_get_state. The vertical field is fov_y.',
        'Leest een CameraView via sly_camera_get_state. De verticale beeldhoek staat in fov_y.'),
    'camera::acquire': text(
        'Returns a camera lease on success. Store it until you explicitly call release.',
        'Geeft bij succes een camerahandle. Bewaar die totdat je release expliciet aanroept.'),
    'camera::set_view': text(
        'Passes a borrowed CameraView and the camera lease to the host. Check the integer status.',
        'Geeft een verwijzing naar CameraView en de camerahandle door aan de host. Controleer de statuscode.'),
    'camera::set_fov': text(
        'Passes a vertical angle in degrees together with the camera lease.',
        'Stuurt de verticale beeldhoek in graden samen met de camerahandle.'),
    'camera::release': text(
        'Explicitly releases the camera lease. Dropping its u64 value alone has no effect.',
        'Geeft de camerahandle expliciet vrij. Het verwijderen van de lokale u64-waarde alleen heeft geen effect.'),
    'version': text(
        'Returns the guest ABI as a Result. Compare the success value with ABI_VERSION.',
        'Geeft de ABI van de mod als Result. Vergelijk de waarde bij succes met ABI_VERSION.'),
    'current_world': text(
        'Returns the active world handle as a Result. Refresh it after the world changes.',
        'Geeft de actieve wereldhandle als Result. Vernieuw die na een wereldwissel.'),
    'message': text(
        'Sends a HUD string of up to 48 bytes and returns a status code. An empty string clears the message.',
        'Stuurt een HUD-tekst van maximaal 48 bytes en geeft een statuscode terug. Een lege tekst wist de melding.')
}


def annotate(headers):
    remaining = set(NOTES)
    for header in headers:
        for symbol in header['symbols']:
            if (symbol['api'] or symbol['access'] != 'public' or
                    symbol['kind'] not in ('function', 'method', 'constructor')):
                continue
            key = symbol['qualified']
            if key not in remaining:
                raise ValueError(f'No unique source note for {key} in {header["path"]}')
            symbol['note'] = NOTES[key]
            remaining.remove(key)
    if remaining:
        raise ValueError(f'Stale source notes: {sorted(remaining)}')
