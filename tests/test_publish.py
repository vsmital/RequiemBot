import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import Mock

from tools.publish import publish


class PublishTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.addCleanup(os.chdir, Path.cwd())
        os.chdir(work.name)
        self.tag = 'v0.1.0-alpha'
        self.archive = 'requiembot-v0.1.0-alpha-win32.zip'
        self.checksum = self.archive + '.sha256'
        Path(self.archive).write_bytes(b'package')
        self.digest = hashlib.sha256(b'package').hexdigest()
        Path(self.checksum).write_text(f'{self.digest}  {self.archive}\n', encoding='ascii')

    def simulate(self, assets):
        self.run = Mock(return_value=subprocess.CompletedProcess(
            [], int(assets is None), json.dumps({'assets': assets})))
        publish('owner/repo', self.tag, self.run)
        return self.run.call_args.args[0]

    def test_create(self):
        command = self.simulate(None)
        self.assertEqual(command[2], 'create')
        self.assertIn('--prerelease', command)

    def test_existing(self):
        command = self.simulate([])
        self.assertEqual(command[2:6], ['upload', self.tag, self.archive, self.checksum])
        self.assertNotIn('--clobber', command)

    def test_partial_and_complete(self):
        assets = [dict(name=self.archive, digest='sha256:' + self.digest)]
        self.assertEqual(self.simulate(assets)[2:6], ['upload', self.tag, self.checksum, '--repo'])
        assets.append(dict(name=self.checksum, digest='sha256:' +
                           hashlib.sha256(Path(self.checksum).read_bytes()).hexdigest()))
        self.assertEqual(self.simulate(assets)[2], 'view')
        self.run.assert_called_once()

    def test_conflict(self):
        with self.assertRaises(ValueError):
            self.simulate([dict(name=self.archive, digest='sha256:wrong')])
        self.run.assert_called_once()

    def test_corruption(self):
        Path(self.archive).write_bytes(b'changed')
        with self.assertRaises(ValueError):
            self.simulate([])
        self.run.assert_not_called()
