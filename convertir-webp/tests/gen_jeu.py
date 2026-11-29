# Jeu d'essai : un WebP par cas de décodage (avec/sans perte, alpha, animé,
# profil ICC petit et gros, 1 pixel, dimensions impaires, fichier tronqué).
#   python3 -I gen_jeu.py <dossier>      (Pillow avec WebP)
import struct, sys, os
from PIL import Image, ImageCms, ImageDraw
d = sys.argv[1]; os.makedirs(d, exist_ok=True); os.chdir(d)
def degrade(w, h, alpha=None):
    im = Image.new('RGBA' if alpha else 'RGB', (w, h)); px = im.load()
    for y in range(h):
        for x in range(w):
            c = (x * 255 // max(1, w - 1), y * 255 // max(1, h - 1), (x * y) % 256)
            px[x, y] = c + ((alpha(x, y),) if alpha else ())
    ImageDraw.Draw(im).ellipse((w // 5, h // 5, w * 4 // 5, h * 4 // 5), outline=(250, 250, 250, 255)[:4 if alpha else 3], width=3)
    return im
srgb = ImageCms.ImageCmsProfile(ImageCms.createProfile('sRGB')).tobytes()
degrade(640, 480).save('lossy_opaque.webp', quality=80)
degrade(640, 480, lambda x, y: 255 if x < 320 else x * 255 // 640).save('lossy_alpha_partiel.webp', quality=80)
degrade(500, 375, lambda x, y: 255 if (x // 25 + y // 25) % 2 else 0).save('lossless_alpha.webp', lossless=True)
degrade(301, 199).save('lossless_opaque.webp', lossless=True)
degrade(640, 480).save('icc_opaque.webp', quality=85, icc_profile=srgb)
degrade(320, 240, lambda x, y: 128 if x < 100 else 255).save('icc_alpha.webp', quality=85, icc_profile=srgb)
degrade(1, 1).save('un_pixel.webp', quality=90)
degrade(17, 13).save('impair.webp', quality=90)
fr = [degrade(200, 150, lambda x, y, k=k: 255 if (x + k * 30) % 60 < 40 else 90) for k in range(3)]
fr[0].save('anime.webp', save_all=True, append_images=fr[1:], duration=100, loop=0)
big = bytearray(srgb) + b'\0' * 150000; big[0:4] = struct.pack('>I', len(big))   # 3 segments APP2
degrade(320, 240).save('icc_gros.webp', quality=80, icc_profile=bytes(big))
src = open('lossy_opaque.webp', 'rb').read(); i = 12
while i < len(src):                    # VP8X + ALPH tout opaque, fabriqué à la main
    t = src[i:i + 4]; n = struct.unpack('<I', src[i + 4:i + 8])[0]
    if t == b'VP8 ': vp8 = src[i:i + 8 + n + (n & 1)]
    i += 8 + n + (n & 1)
ch = lambda t, b: t + struct.pack('<I', len(b)) + b + (b'\0' if len(b) & 1 else b'')
vp8x = ch(b'VP8X', bytes([0x10, 0, 0, 0]) + struct.pack('<I', 639)[:3] + struct.pack('<I', 479)[:3])
corps = b'WEBP' + vp8x + ch(b'ALPH', b'\0' + b'\xff' * (640 * 480)) + vp8
open('alpha_opaque_fabrique.webp', 'wb').write(b'RIFF' + struct.pack('<I', len(corps)) + corps)
open('corrompu.webp', 'wb').write(src[:len(src) // 2])
