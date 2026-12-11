"""Preview the baked sword frames using the player's playback timing; no game execution."""
import json
import struct
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
BAKED = ROOT / 'Resource/Baked'
OUTPUT = ROOT / 'Resource/Blender/Combat/Previews'
manifest = json.loads((BAKED / 'manifest.json').read_text(encoding='utf-8'))
combat = json.loads((ROOT / 'Resource/Blender/Combat/combat_manifest.json').read_text(encoding='utf-8'))
clip = next(c for c in combat['clips'] if c['name'] == 'Sword_Attack')
asset = manifest['assets']['PlayerSword']
phases = [sample['phase'] for sample in asset['frames'] if sample['clip'] == 'Sword_Attack']
hit_phase = (next(e['frame'] for e in clip['events'] if e['name'] == 'Hit_Peak') - 1) / 36
binary = (BAKED / 'world-atlas.bin').read_bytes()
atlas = Image.open(BAKED / 'world-atlas.png').convert('RGBA')


def tile(direction, frame):
    index = asset['first'] + direction * 22 + 10 + frame
    x, y, w, h, left, top, _, _ = struct.unpack_from('<IIIIffff', binary, 24 + index * 32)
    image = Image.new('RGBA', (192, 192), (40, 44, 47, 255))
    image.alpha_composite(atlas.crop((x, y, x+w, y+h)), (96+round(left), 144+round(top)))
    return image


sheet = Image.new('RGB', (1536, 856), (40, 44, 47))
draw = ImageDraw.Draw(sheet)
for direction in range(4):
    for frame in range(8):
        sheet.paste(tile(direction, frame).convert('RGB'), (frame*192, direction*214))
        draw.text((frame*192+8, direction*214+193),
                  str(clip['bake_frames'][frame]), fill='white')
sheet.save(OUTPUT / 'Sword_Attack_Baked.png')


def smooth(t):
    return t*t*(3-2*t)


def phase_at(age):
    if age < .09:
        return smooth(age/.09) * hit_phase * (2/3)
    if age < .16:
        return hit_phase*(2/3) + hit_phase/3*((age-.09)/.07)**2
    if age < .23:
        return hit_phase + (1-hit_phase)/6*(1-(1-(age-.16)/.07)**2)
    if age < .28:
        return hit_phase+(1-hit_phase)/6+(1-hit_phase)/4*smooth((age-.23)/.05)
    return hit_phase+(1-hit_phase)*5/12+(1-hit_phase)*7/12*smooth((age-.28)/.28)


images = []
for tick in range(29):
    phase = phase_at(tick*.02)
    frame = 0
    while frame < 7 and phase >= (phases[frame]+phases[frame+1])*.5:
        frame += 1
    if frame > 0 and phase < hit_phase and phases[frame] >= hit_phase:
        frame -= 1
    image = Image.new('RGB', (384, 384), (40, 44, 47))
    for direction in range(4):
        image.paste(tile(direction, frame).convert('RGB'), ((direction % 2)*192, (direction//2)*192))
    images.append(image.resize((768, 768), Image.Resampling.NEAREST))
images[0].save(OUTPUT / 'Sword_Attack_Baked.gif', save_all=True, append_images=images[1:],
               duration=[20]*28+[240], loop=0, disposal=2)
print('SWORD_PREVIEW_COMPLETE')
