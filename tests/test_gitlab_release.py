from pathlib import Path
import importlib.util, json, os, tempfile, unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
MODULE=ROOT/'launcher/linux/gitlab_release.py'

def load(path):
    spec=importlib.util.spec_from_file_location(path.stem,path)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

class GitLabReleases(unittest.TestCase):
    def setUp(self):
        self.api=load(MODULE)
        self.raw=self.api.PROJECT+'/-/raw/'+'a'*40+'/v0.1.4/'
        self.page=self.api.PROJECT+'/-/releases/v0.1.4'
        self.link=dict(name=self.api.APPIMAGE,url=self.raw+self.api.APPIMAGE+'?inline=false')
        self.release=dict(tag_name='v0.1.4',released_at='2025-01-01T08:00:00.000Z',upcoming_release=False,
                          _links=dict(self=self.page),assets=dict(links=[self.link]))

    def pointer(self):
        return ('version https://git-lfs.github.com/spec/v1\noid sha256:'+'a'*64+'\nsize 120\n').encode()

    def test_linux_feed(self):
        def latest(*items):
            with patch.object(self.api,'read',side_effect=[json.dumps(items).encode(),self.pointer()]) as fetch:
                selected=self.api.query('GitLab','0.1.2',None)
                fetch.assert_any_call('https://gitlab.com/api/v4/projects/90893316/releases?per_page=30',4*1024*1024)
                return selected['version'] if selected else ''
        newer=json.loads(json.dumps(self.release).replace('v0.1.4','v0.1.10'))
        self.assertEqual(latest(newer,self.release),'0.1.10')
        for changes in [dict(tag_name='v0.1.3'),dict(prerelease=True),dict(draft=True),dict(upcoming_release=True),
                        dict(released_at='2999-01-01T00:00:00Z'),dict(_links={}),dict(assets=dict(links=[self.link]*2))]:
            self.assertEqual(latest({**self.release,**changes}),'')
        for bad in ['https://example.org/'+self.api.APPIMAGE,self.raw+'Windows-x64.zip',
                    self.raw.replace('a'*40,'release-assets')+self.api.APPIMAGE,self.link['url']+'&next=bad']:
            self.assertEqual(latest({**self.release,'assets':dict(links=[dict(self.link,url=bad)])}),'')
        self.assertIsNone(self.api.NoRedirect().redirect_request(None,None,302,'',{},'https://example.org'))

    def test_delta_same_revision_only(self):
        updater=load(MODULE.with_name('update.py'))
        name='precog-update-from-0.1.3.json'
        archive='Precog-Update-0.1.3-to-0.1.4.zip'
        info=dict(from_version='0.1.3',version='0.1.4',sha256='a'*64,manifest_sha256='f'*64,bytes=120,archive=archive)
        links=self.release['assets']['links']
        links.extend([dict(name=name,url=self.raw+name),dict(name=archive,url=self.raw+archive)])
        def fixture(url,limit):
            if url==self.api.GH_FEED:return b'[]'
            if url==self.api.FEED:return json.dumps([self.release]).encode()
            if '/repository/files/' in url:return self.pointer()
            self.assertEqual(url,self.raw+name)
            return json.dumps(info).encode()
        with tempfile.TemporaryDirectory() as tmp,patch.dict(os.environ,{},clear=True), \
                patch.object(updater,'manifest',return_value=dict(version='0.1.3')), \
                patch.object(updater,'gitlab',return_value=vars(self.api)), \
                patch.object(self.api,'read',side_effect=fixture) as fetch:
            self.assertEqual(updater.check(Path(tmp))['url'],self.raw+archive)
            fetch.assert_any_call(self.raw+name,65536)
            links[-1]['url']=links[-1]['url'].replace('a'*40,'b'*40)
            self.assertIsNone(updater.check(Path(tmp)))
            os.environ['RECOMPLAUNCHER']='1'
            self.assertIsNone(updater.check(Path(tmp)))
            self.assertEqual(fetch.call_count,6)

if __name__=='__main__': unittest.main()
