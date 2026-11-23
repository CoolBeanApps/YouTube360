"""Compile the production metadata task with host threading and standard-IO XML."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
xml=root/'native-source/xbmc360/guilib/tinyxml'
out=root/'build/async-host';out.mkdir(parents=True,exist_ok=True)
# Only file IO differs. Parsing and the metadata task remain production code.
source=(xml/'tinyxml.cpp').read_text().replace('#define USE_XBMC_FILESYSTEM','// Host test: use the existing standard C file IO branch.')
source=source.replace('bool TiXmlBase::condenseWhiteSpace = true;', 'bool TiXmlBase::condenseWhiteSpace = false;')
(out/'tinyxml.cpp').write_text(source)
command=['g++','-O2','-std=c++11','-pthread','-I'+str(xml),str(root/'tests/async_test.cpp'),str(out/'tinyxml.cpp')]
command += [str(xml/name) for name in ['tinyxmlparser.cpp','tinyxmlerror.cpp','tinystr.cpp']]
command += ['-o',str(out/'async-tests')]
subprocess.run(command,check=True)
subprocess.run([str(out/'async-tests')],check=True,timeout=15)
