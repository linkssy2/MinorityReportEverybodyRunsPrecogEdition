"""Offline native AppImage and Proton patch discovery and failover."""
import hashlib, io, json, os, tempfile, unittest
from pathlib import Path
from unittest.mock import patch
import gitlab_release as api
from update import validate_offer


class Reply(io.BytesIO):
    status=200
    headers={}
    def __init__(self,url,data):
        super().__init__(data)
        self.url=url

    def geturl(self):
        return self.url


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        self.data=b'patch'
        self.sha=hashlib.sha256(self.data).hexdigest()
        self.offer=dict(version='0.2.0',from_version='0.1.0',archive='Precog-Update-0.1.0-to-0.2.0.zip',
                        bytes=len(self.data),sha256=self.sha,manifest_sha256='0'*64)
        self.down=set()
        self.urls=[]
        self.bad_hash=False
        self.partial=None
        transport=patch.object(api.urllib.request.OpenerDirector,'open',side_effect=self.open)
        transport.start()
        self.addCleanup(transport.stop)
        self.addCleanup(api.retry_after.clear)

    def open(self,req,timeout):
        url=req.full_url
        self.urls.append(url)
        if url in self.down:raise TimeoutError()
        page=api.PROJECT+'/-/releases/v0.2.0'
        names=[api.APPIMAGE,'precog-update-from-0.1.0.json',self.offer['archive']]
        stamp='2024-01-02T01:01:01Z'
        if url==api.FEED:
            raw=api.PROJECT+'/-/raw/'+'f'*40+'/v0.2.0/'
            data=json.dumps([dict(tag_name='v0.2.0',released_at=stamp,upcoming_release=False,
                                 _links=dict(self=page),assets=dict(links=[dict(name=n,url=raw+n) for n in names]))]).encode()
        elif url==api.GH_FEED:
            raw=api.GITHUB+'/releases/download/v0.2.0/'
            assets=[dict(name=n,state='uploaded',size=5,digest='sha256:'+('9'*64 if self.bad_hash else self.sha),
                         browser_download_url=raw+n) for n in names]
            data=json.dumps([dict(tag_name='v0.2.0',published_at=stamp,prerelease=False,draft=False,
                                  html_url=api.GITHUB+'/releases/tag/v0.2.0',assets=assets)]).encode()
        elif '/repository/files/' in url:
            data=('version https://git-lfs.github.com/spec/v1\noid sha256:'+self.sha+'\nsize 5\n').encode()
        elif url.endswith('.json'):data=json.dumps(self.offer).encode()
        elif req.get_method()=='HEAD':data=b''
        else:data=self.data[:2] if url==self.partial else self.data
        return Reply(url,data)

    def test_discovery(self):
        for feed,host in [(api.FEED,'GitHub'),(api.GH_FEED,'GitLab')]:
            self.down={feed}
            actual=api.latest_native('0.1.0')
            self.assertEqual(actual['source'],host)
            self.assertIn(actual['release_url'],self.urls)
        self.down={api.FEED,api.GH_FEED}
        with self.assertRaises(OSError):api.latest_native('0.1.0')
        self.down.clear()
        self.assertIsNone(api.latest_native('0.2.0'))
        self.bad_hash=True
        with self.assertRaises(ValueError):api.latest_native('0.1.0')
        self.urls.clear()
        with patch.dict(os.environ,RECOMPLAUNCHER='1'):
            self.assertIsNone(api.latest_native('0.1.0'))
        self.assertFalse(self.urls)

    def test_restart(self):
        offer=api.latest_native('0.1.0',validate_offer)
        for _ in range(2):
            self.urls.clear()
            self.partial=offer['url']
            with tempfile.TemporaryDirectory() as folder:
                target=Path(folder)/'update.zip'
                api.download(offer,target)
                self.assertEqual(target.read_bytes(),self.data)
                self.assertEqual(self.urls,[offer['url'],offer['mirror']])
            offer['url'],offer['mirror']=offer['mirror'],offer['url']
        self.data=b'wrong'
        self.partial=None
        self.urls.clear()
        with tempfile.TemporaryDirectory() as folder,self.assertRaises(ValueError):
            api.download(offer,Path(folder)/'update.zip')
        self.assertEqual(self.urls,[offer['url']])
