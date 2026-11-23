"""Verify production C++ QR images with an independent decoder (Pillow, zxing-cpp)."""
from pathlib import Path
import subprocess
import zxingcpp
from PIL import Image
root = Path(__file__).resolve().parents[1]
out = root / 'build'
out.mkdir(exist_ok=True)
subprocess.run(['g++', '-std=c++03', '-Wall', '-Wextra', '-I', str(root / 'src'),
                str(root / 'tests/qr_test.cpp'), '-o', str(out / 'qr-tests')], check=True)
subprocess.run([str(out / 'qr-tests'), str(out)], check=True)
urls = ['https://www.google.com/device',
        'https://accounts.google.com/o/oauth2/device/usercode?user_code=ABCD-EFGH&test=local-qr-decoding']
for n, url in enumerate(urls):
    result = zxingcpp.read_barcode(Image.open(out / f'login-qr-{n}.bmp'))
    assert result and result.text == url, (n, result)
    print(f'QR {n}: independently decoded URL matches exactly.')
print('2 QR decode checks passed.')
