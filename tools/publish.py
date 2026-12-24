"""Publish a verified player package from the release job's dist directory."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess


def publish(repo, tag, run=subprocess.run):
    if not re.fullmatch(r'v[0-9]+\.[0-9]+\.[0-9]+(?:-[a-z0-9]+(?:\.[a-z0-9]+)*)?', tag):
        raise ValueError('Invalid version tag')
    archive = Path(f'requiembot-{tag}-win32.zip')
    checksum = Path(f'{archive}.sha256')
    digests = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in (archive, checksum)}
    if checksum.read_text('ascii').splitlines() != [f'{digests[archive.name]}  {archive.name}']:
        raise ValueError('Package checksum or filename mismatch')

    def gh(*args, check=True):
        return run(['gh', 'release', *args, '--repo', repo], check=check,
                   stdout=subprocess.PIPE, text=True)

    # Creating a tag through the Releases UI also creates the release before CI runs.
    view = gh('view', tag, '--json', 'assets', check=False)
    if view.returncode:
        flags = ['--prerelease'] if tag.startswith('v0.') or '-' in tag else []
        gh('create', tag, *digests, '--verify-tag', '--title', f'RequiemBot {tag}',
           '--generate-notes', *flags)
        return

    pending = digests.copy()
    for asset in json.loads(view.stdout)['assets']:
        name = asset['name']
        if name in pending:
            if asset.get('digest') != 'sha256:' + pending[name]:
                raise ValueError(f'Cannot verify existing asset {name}, refusing to overwrite')
            del pending[name]
    if pending:
        gh('upload', tag, *pending)
    else:
        print('Both release assets already match')


if __name__ == '__main__':
    publish(os.environ['GITHUB_REPOSITORY'], os.environ['TAG'])
