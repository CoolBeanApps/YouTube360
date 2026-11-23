from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess,xml.etree.ElementTree as ET,datetime,socket,time
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import rsa,ec

root=Path(__file__).resolve().parents[1];base=root/'native-source/libraries/libcurl';tls=base/'mbedTLS';out=root/'build/tls-host';out.mkdir(parents=True,exist_ok=True)
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
sources=[tls/row.attrib['Include'].replace('\\','/') for row in ET.parse(tls/'mbedtls.vcxproj').getroot().findall('.//m:ClCompile',ns) if 'Include' in row.attrib and not row.attrib['Include'].endswith('entropy_poll_xbox360.c')]
flags=['gcc','-O2','-std=c99','-D_POSIX_C_SOURCE=200809L','-DMBEDTLS_CONFIG_FILE="mbedtls/config-xbox360.h"','-I'+str(tls/'include'),'-I'+str(base/'lib/vtls')]
def compile(path):
 target=out/(path.stem+'.o');cmd=flags+['-c',str(path),'-o',str(target)]
 subprocess.run(cmd,check=True,capture_output=True);return target
with ThreadPoolExecutor(6) as pool:objects=list(pool.map(compile,sources+[root/'tests/tls_probe.c']))
exe=out/'tls-probe';subprocess.run(['gcc']+[str(p) for p in objects]+['-o',str(exe)],check=True)
now=datetime.datetime.now(datetime.timezone.utc)
key=rsa.generate_private_key(public_exponent=65537,key_size=2048)
ca_name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'YouTube360 TLS fixture CA')])
ca=x509.CertificateBuilder().subject_name(ca_name).issuer_name(ca_name).public_key(key.public_key()).serial_number(x509.random_serial_number()).not_valid_before(now-datetime.timedelta(days=3)).not_valid_after(now+datetime.timedelta(days=10)).add_extension(x509.BasicConstraints(ca=True,path_length=None),critical=True).add_extension(x509.KeyUsage(digital_signature=True,key_cert_sign=True,crl_sign=True,content_commitment=False,key_encipherment=False,data_encipherment=False,key_agreement=False,encipher_only=False,decipher_only=False),critical=True).sign(key,hashes.SHA256())
(out/'ca.pem').write_bytes(ca.public_bytes(serialization.Encoding.PEM));(out/'bad.pem').write_text('not a certificate')
server_key=rsa.generate_private_key(public_exponent=65537,key_size=2048)
(out/'server.key').write_bytes(server_key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()))
def server_certificate(expired=False,leaf_key=None):
 return x509.CertificateBuilder().subject_name(x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'localhost')])).issuer_name(ca_name).public_key((leaf_key or server_key).public_key()).serial_number(x509.random_serial_number()).not_valid_before(now-datetime.timedelta(days=2)).not_valid_after(now-datetime.timedelta(days=1) if expired else now+datetime.timedelta(days=2)).add_extension(x509.SubjectAlternativeName([x509.DNSName('localhost')]),critical=False).sign(key,hashes.SHA256())
for name,expired in [('server',False),('expired',True)]: (out/(name+'.pem')).write_bytes(server_certificate(expired).public_bytes(serialization.Encoding.PEM))
ec_key=ec.generate_private_key(ec.SECP256R1())
(out/'ecdsa.key').write_bytes(ec_key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()))
(out/'ecdsa.pem').write_bytes(server_certificate(leaf_key=ec_key).public_bytes(serialization.Encoding.PEM))
checks=0
def probe(label,host,port,trust,hostname,ok):
 global checks
 p=subprocess.run([str(exe),host,str(port),str(trust),hostname],capture_output=True,text=True,timeout=12)
 if (p.returncode==0)!=ok:raise AssertionError(label+'\n'+p.stdout+p.stderr)
 checks+=1;print('PASS: '+label+'\n'+p.stdout,flush=True)
def exercise(name,expired=False):
 s=socket.socket();s.bind(('127.0.0.1',0));port=s.getsockname()[1];s.close()
 process=subprocess.Popen(['openssl','s_server','-quiet','-www','-accept','127.0.0.1:'+str(port),'-cert',str(out/(name+'.pem')),'-key',str(out/('ecdsa.key' if name=='ecdsa' else 'server.key')),'-tls1_2'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 try:
  for _ in range(40):
   try:
    with socket.create_connection(('127.0.0.1',port),timeout=.1):break
   except OSError:time.sleep(.05)
  if name=='ecdsa':probe('ECDSA server certificate and ECDHE-ECDSA cipher verified','127.0.0.1',port,out/'ca.pem','localhost',True)
  elif expired:probe('expired certificate rejected','127.0.0.1',port,out/'ca.pem','localhost',False)
  else:
   probe('missing trust reproduces the old verification failure','127.0.0.1',port,'EMPTY','localhost',False)
   probe('production CA loader enables verified TLS 1.2','127.0.0.1',port,out/'ca.pem','localhost',True)
   probe('incorrect server hostname rejected','127.0.0.1',port,out/'ca.pem','wrong.example',False)
 finally:process.terminate();process.wait(timeout=3)
probe('bundled public CA file parses with Xbox configuration','PARSE',0,root/'youtube360-cacert.pem','localhost',True)
probe('missing CA file rejected','PARSE',0,out/'missing.pem','localhost',False)
probe('malformed CA file rejected','PARSE',0,out/'bad.pem','localhost',False)
exercise('server');exercise('expired',True);exercise('ecdsa')
print(str(checks)+' TLS configuration checks passed. Host socket/entropy adapters used; physical Xbox TLS is not yet verified.',flush=True)
