"""The smallest module the launcher can prepare and start. Tests only."""
NOT_PREPARED, NO_DUMP, WRONG_DUMP = 4, 10, 11


def status(context):
    installed = (context.install / 'game.txt').is_file()
    return {'installed': installed, 'playable': installed, 'keeps_release': False,
            'needs_dump': not installed, 'saves': 0, 'missing': [], 'update': {'available': False}}


def prepare(context):
    if context.dump is None:
        context.fail(NO_DUMP, 'Choose a disc image.')
    if context.dump.read_text(errors='replace') != 'demo\n':
        context.fail(WRONG_DUMP, 'Not the demo disc.')
    context.install.mkdir()
    (context.install / 'game.txt').write_text('ready\n')
    context.stage('done', 1.0)


def play(context):
    if not status(context)['installed']:
        context.fail(NOT_PREPARED, 'Prepare it first.')
    return {'argv': ['/bin/bash', str(context.directory / 'launch.sh'), *(['loud'] if context.options['loud'] else [])]}


def view(context):
    context.fail(NOT_PREPARED, 'No viewer.')
