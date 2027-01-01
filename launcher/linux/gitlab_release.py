"""Standalone Linux AppImage links and Proton patches from both public release feeds."""
from concurrent.futures import ThreadPoolExecutor, as_completed
from datetime import datetime, timezone
from email.utils import parsedate_to_datetime
import hashlib, http.client, json, os, re, time, urllib.error, urllib.request

PROJECT='https://gitlab.com/linkssy4/minority-report-everybody-runs-precog-edition'
API='https://gitlab.com/api/v4/projects/90893316'
FEED=API+'/releases?per_page=30'
GITHUB='https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition'
GH_FEED='https://api.github.com/repos/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases?per_page=30'
APPIMAGE='Precog-Edition-Linux-x86_64.AppImage'
RELEASE_VERSION='0.1.5'
VERSION=r'[0-9]{1,4}\.[0-9]{1,4}\.[0-9]{1,4}'
RAW=re.compile(re.escape(PROJECT)+r'/-/raw/([0-9a-f]{40})/v('+VERSION+r')/([a-zA-Z0-9._-]{1,128})(?:\?inline=false)?')
retry_after={}


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args):
        return None


def managed():
    return os.environ.get('RECOMPLAUNCHER')=='1' or bool(os.environ.get('RECOMPLAUNCHER_DATA'))


def number(value):
    if not isinstance(value,str) or not re.fullmatch(VERSION,value):
        raise ValueError('Invalid release version')
    return tuple(map(int,value.split('.')))


def request(url,method='GET'):
    if managed():
        raise ValueError('RecompLauncher manages updates.')
    github=url.startswith(GITHUB+'/releases/download/')
    if not (url in (FEED,GH_FEED) or RAW.fullmatch(url)
            or re.fullmatch(re.escape(API)+r'/repository/files/v'+VERSION+r'%2F[a-zA-Z0-9._-]{1,128}/raw\?ref=[a-f0-9]{40}&lfs=false',url)
            or re.fullmatch(re.escape(GITHUB)+r'/releases/download/v'+VERSION+r'/[a-zA-Z0-9._-]{1,128}',url)
            or method=='HEAD' and re.fullmatch('(?:'+re.escape(GITHUB+'/releases/tag/v')+'|'+re.escape(PROJECT+'/-/releases/v')+')'+VERSION,url)):
        raise ValueError('Unexpected release URL')
    req=urllib.request.Request(url,method=method,headers={'User-Agent':'PrecogEdition/'+RELEASE_VERSION,'Accept-Encoding':'identity'})
    try:
        response=urllib.request.build_opener(GitHubRedirect() if github else NoRedirect()).open(req,timeout=10)
    except urllib.error.HTTPError as error:
        if 300<=error.code<400:
            raise ValueError('Unexpected redirect') from error
        defer('GitHub' if url==GH_FEED or url.startswith(GITHUB+'/') else 'GitLab',error.headers)
        raise
    if response.status!=200 or response.geturl()!=url and not (github and cdn(response.geturl())):
        response.close()
        raise ValueError('Unexpected release response')
    return response


def read(url,limit):
    with request(url) as response:
        data=response.read(limit+1)
    if len(data)>limit:
        raise ValueError('Response too large')
    return data


def candidates(releases,hub=False):
    if not isinstance(releases,list):
        raise ValueError('Invalid release feed')
    for r in releases:
        if (not isinstance(r,dict) or r.get('upcoming_release',False if hub else None) is not False
                or r.get('draft',None if hub else False) is not False or r.get('prerelease',None if hub else False) is not False):
            continue
        tag=r.get('tag_name')
        if not isinstance(tag,str) or not re.fullmatch('v'+VERSION,tag):
            continue
        page=(GITHUB+'/releases/tag/' if hub else PROJECT+'/-/releases/')+tag
        links=r.get('_links')
        if hub:
            if r.get('html_url')!=page:continue
        elif not isinstance(links,dict) or links.get('self')!=page:continue
        stamp=r.get('published_at' if hub else 'released_at')
        if not isinstance(stamp,str):continue
        try:
            when=datetime.fromisoformat(stamp.replace('Z','+00:00'))
            if when.tzinfo is None or when>datetime.now(timezone.utc):continue
        except (ValueError,OverflowError):continue
        assets=r.get('assets')
        if not hub and isinstance(assets,dict):assets=assets.get('links')
        if isinstance(assets,list):
            yield tag[1:],assets,page


def asset(links,version,name,hub):
    matches=[a for a in links if isinstance(a,dict) and a.get('name')==name]
    if len(matches)!=1:return
    item=matches[0]
    url=item.get('browser_download_url' if hub else 'url')
    if not isinstance(url,str):return
    if hub:
        if item.get('state')=='uploaded' and url==GITHUB+'/releases/download/v'+version+'/'+name:return url
    else:
        match=RAW.fullmatch(url)
        if match and match.groups()[1:]==(version,name):return url


def identity(links,v,name,url,hub):
    if hub:
        item=next(a for a in links if isinstance(a,dict) and a.get('name')==name)
        digest,size=item.get('digest'),item.get('size')
        if not isinstance(digest,str) or not re.fullmatch('sha256:[a-f0-9]{64}',digest):
            raise ValueError('Missing GitHub checksum')
        digest=digest[7:]
    else:
        commit=RAW.fullmatch(url)[1]
        raw=read(f'{API}/repository/files/v{v}%2F{name}/raw?ref={commit}&lfs=false',1024)
        pointer=re.fullmatch(rb'version https://git-lfs\.github\.com/spec/v1\noid sha256:([0-9a-f]{64})\nsize ([1-9][0-9]{0,9})\n',raw)
        if not pointer:raise ValueError('Invalid Git LFS identity')
        digest,size=pointer[1].decode('ascii'),int(pointer[2])
    if type(size) is not int or not 0<size<=2*1024**3:
        raise ValueError('Invalid asset size')
    return digest,size


def query(host,current,validate):
    hub=host=='GitHub'
    if retry_after.get(host,0)>time.time():raise TimeoutError()
    try:
        feed=json.loads(read(GH_FEED if hub else FEED,4*1024*1024).decode('utf-8'))
        if not isinstance(feed,list):raise ValueError('Invalid release feed')
    except ValueError as error:
        raise OSError('Invalid release feed') from error
    for v,links,page in sorted(candidates(feed,hub),key=lambda r:number(r[0]),reverse=True):
        if number(v)<=number(current):continue
        name='Precog-Update-'+current+'-to-'+v+'.zip' if validate else APPIMAGE
        url=asset(links,v,name,hub)
        if not url:continue
        offer={}
        if validate:
            descriptor=asset(links,v,'precog-update-from-'+current+'.json',hub)
            if not descriptor or descriptor.rsplit('/',1)[0]!=url.rsplit('/',1)[0]:continue
            offer=json.loads(read(descriptor,65536))
            validate(offer,current)
            if offer['version']!=v or offer['archive']!=name:raise ValueError('Patch identity mismatch')
            offer.pop('mirror',None)
        digest,size=identity(links,v,name,url,hub)
        if validate and (digest!=offer['sha256'] or size!=offer['bytes']):
            raise ValueError('Patch checksum or size mismatch')
        offer.update(version=v,url=url,release_url=page,sha256=digest,bytes=size,source=host)
        return offer


def latest_native(current=RELEASE_VERSION,validate=None):
    if managed():return None
    number(current)
    offers=[]
    failed=[]
    with ThreadPoolExecutor(max_workers=2) as workers:
        jobs={workers.submit(query,host,current,validate):host for host in ('GitHub','GitLab')}
        for job in as_completed(jobs):
            try:
                offer=job.result()
                if offer:offers.append(offer)
            except (OSError,http.client.HTTPException,json.JSONDecodeError,UnicodeError,RecursionError):
                failed.append(jobs[job])
    if not offers:
        if failed:raise OSError('Check unavailable on '+', '.join(failed)+'. Retry later.')
        return None
    offers.sort(key=lambda o:number(o['version']),reverse=True)
    best=offers[0]
    if len(offers)==2 and best['version']==offers[1]['version']:
        if any(best.get(k)!=offers[1].get(k) for k in ('bytes','sha256','manifest_sha256')):
            raise ValueError('Conflicting release identities')
        if validate:best['mirror']=offers[1]['url']
    if not validate:
        for item in offers:
            if item['version']!=best['version']:continue
            try:
                with request(item['release_url'],'HEAD'):pass
                best=item
                break
            except (OSError,http.client.HTTPException):
                failed.append(item['source'])
        else:raise OSError('Release page unavailable. Retry later.')
    best['notice']=' '+', '.join(failed)+' unavailable.' if failed else ''
    return best


def download(offer,path):
    if managed():raise ValueError('RecompLauncher manages updates.')
    for url in [offer['url']]+([offer['mirror']] if offer.get('mirror') else []):
        try:
            response=request(url)
        except (OSError,http.client.HTTPException):
            continue
        with response:
            length=response.headers.get('Content-Length')
            if length is not None and (not length.isdecimal() or int(length)!=offer['bytes']):
                raise ValueError('Patch size mismatch')
            with path.open('xb') as out:
                total=0
                digest=hashlib.sha256()
                while True:
                    try:block=response.read(1024*1024)
                    except (OSError,http.client.HTTPException):break
                    if not block:break
                    total+=len(block)
                    if total>offer['bytes']:raise ValueError('Download too large')
                    digest.update(block)
                    out.write(block)
            if total==offer['bytes']:
                if digest.hexdigest()!=offer['sha256']:raise ValueError('Patch checksum mismatch')
                return
            path.unlink()
    raise OSError('Download interrupted. Retry later.')

class GitHubRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, message, headers, new_url):
        if request.full_url.startswith(GITHUB + '/releases/download/') and cdn(new_url):
            return super().redirect_request(request, fp, code, message, headers, new_url)
        return None


def cdn(url):
    return url.startswith('https://release-assets.githubusercontent.com/') and '#' not in url


def defer(host, headers):
    value = (headers or {}).get('Retry-After')
    if not value:
        return
    try:
        until = time.time() + int(value) if value.isdecimal() else parsedate_to_datetime(value).timestamp()
        retry_after[host] = max(retry_after.get(host, 0), until)
    except (ValueError, TypeError, OverflowError, OSError):
        pass

