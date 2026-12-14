# Erick Marquez
# 25-Jan-2025
# All sprite filenames must be unique, regardless of directory hierarchy.
# warning: Each bitmap in the same folder will share a PLUT. If you have sprites that look the same but
# the desired effect is to have different colors, place them in their own folders. See the virus sprites as an example.

import os
import filetype
import shutil
import argparse
from pathlib import Path
import re;

class Cel:
    def __init__(self):
        self.path = None
        self.is_root = False

temp_dir = None
image_list = []
cel_list = []

# while this script can be fully dynamic and recursively process all files scanned, 
# this also unfortunately may change processing order while new directories are added, thus changing
# the order in which cels appear into the master cel file generated which impacts what a game expects.
# I'm specifying the order in which I want directories traversed in order to obtain consistency.
source_directories = [
    '8bpp'+os.sep+'weapons'+os.sep+'pistol',
    '8bpp'+os.sep+'weapons'+os.sep+'shotgun',
    '8bpp'+os.sep+'weapons'+os.sep+'mgun',
    '8bpp'+os.sep+'weapons'+os.sep+'detonator',
    '8bpp'+os.sep+'weapons'+os.sep+'fist',
    '4bpp'+os.sep+'forb',
    '4bpp'+os.sep+'blood',
    '4bpp'+os.sep+'impact',
    '4bpp'+os.sep+'telep',
    '1bpp'+os.sep+'shadow',
    '8bpp'+os.sep+'ceno',
    '4bpp'+os.sep+'pickups'+os.sep+'shotgun',
    '4bpp'+os.sep+'pickups'+os.sep+'mgun',
    '4bpp'+os.sep+'pickups'+os.sep+'pistol',
    '4bpp'+os.sep+'pickups'+os.sep+'medkit',
    '8bpp'+os.sep+'spider',
    '4bpp'+os.sep+'mine',
    '8bpp'+os.sep+'weapons'+os.sep+'mine',
    '4bpp'+os.sep+'boom',
    '4bpp'+os.sep+'gib',
    '4bpp'+os.sep+'pickups'+os.sep+'armor',
    '4bpp'+os.sep+'pickups'+os.sep+'mine',
    '4bpp'+os.sep+'pickups'+os.sep+'virus_a',
    '4bpp'+os.sep+'pickups'+os.sep+'virus_b',
    '4bpp'+os.sep+'pickups'+os.sep+'virus_c',
    '4bpp'+os.sep+'pickups'+os.sep+'virus_d',
    '8bpp'+os.sep+'weapons'+os.sep+'saw',
    '4bpp'+os.sep+'pickups'+os.sep+'saw',
    '4bpp'+os.sep+'forb2',
    '8bpp'+os.sep+'weapons'+os.sep+'plasma',
    '4bpp'+os.sep+'pickups'+os.sep+'plasma',
    '2bpp'+os.sep+'arrows',
    '4bpp'+os.sep+'pickups'+os.sep+'rad',
    '8bpp'+os.sep+'camper',
    '4bpp'+os.sep+'pickups'+os.sep+'charge',
    '4bpp'+os.sep+'blob',
    '8bpp'+os.sep+'hunter',
    '4bpp'+os.sep+'siren',
    '4bpp'+os.sep+'explo',
    '8bpp'+os.sep+'tank',
    '4bpp'+os.sep+'queen'
]

''' A place to fiddle '''
def make_temp_dir():
    global temp_dir
    temp_dir = os.path.dirname(os.path.realpath(__file__)) + os.sep + 'tmp'
    # delete if it already exists, including everything inside it
    if os.path.isdir(temp_dir):
        shutil.rmtree(temp_dir)
    os.makedirs(temp_dir)
    
''' Info-only call '''
def dump_cel_list():
    global cel_list 
    for index, value in enumerate(cel_list):
        print(index, '\t', value) 

''' Gather up all bmp files to convert '''
def gather_images(dir):
    global image_list
    sub_dirs = []
    first = True

    print(f"working directory \"{dir}\"")

    for filename in sorted(os.listdir(dir)):
        f = os.path.join(dir, filename)
        if os.path.isfile(f) == False:
            if f not in sub_dirs:
                sub_dirs.append(f)
            continue
        data = filetype.guess(f)
        if hasattr(data, 'mime') == False:
            continue 
        # bmp only
        if data.mime == 'image/bmp':
            cel = Cel()
            cel.path = f
            cel.is_root = first 
            first = False
            image_list.append(cel)    
    for d in sub_dirs:
        gather_images(d)

''' Convert gathered bmp files to 3DO cel files '''
def convert_images():
    global image_list
    global cel_list
    source_cel = None
    if temp_dir == None:
        raise Exception("no temp dir found")
    for el in image_list:
        # figure out the bit depth of this file by using the path
        path = el.path
        result = re.search(r'([0-9]+)+bpp', path)
        bpp = result.group(1)
        dest = temp_dir +os.sep+ os.path.basename(path) + '.cel'
        coded_value = 'false' if bpp == '16' else 'true'

        if el.is_root:
            #print("\n\n")
            cmd = f"3it to-cel {path} --bpp {bpp} --coded {coded_value} --ccb-alsc set --packed true -o {dest}"                      
            source_cel = dest
        else:
            if source_cel is None:
                print("Error, null source cel\n")
                exit()
            #cmd = f"3it to-cel {path} --bpp {bpp} --coded {coded_value} --ccb-alsc set --packed true -o {dest}" 
            cmd = f"3it to-cel {path} --bpp {bpp} --coded {coded_value} --ccb-alsc set --packed true --external-palette {source_cel} -o {dest}"

        print(cmd)
        os.system(cmd)
        cel_list.append(dest)

''' Create single concatenated cel list from all created cel files '''
def build_cel_list(out):
    global cel_list
    global temp_dir
    print(f"concatenating {len(cel_list)} cel files")

    # process 50 entries at a time to keep windows commands happy
    batches_created = 0
    cel_count = 0

    for i in range(len(cel_list)):
        if cel_count == 0:
            cmd = 'type'

        cmd += ' ' + cel_list[i]

        cel_count = cel_count + 1

        if cel_count >= 50 or i + 1 >= len(cel_list):
            batches_created = batches_created + 1
            cel_count = 0
            cmd += ' > ' + temp_dir + os.sep + 'spriteccbs_part'+str(batches_created)+'.cel'
            os.system(cmd)

    # now join all parts 
    if batches_created == 1:
        # simple case 
        shutil.move(temp_dir + os.sep + 'spriteccbs_part1.cel', out + os.sep + 'spriteccbs.cel')
    else:
        # join them all
        cmd = 'type'
        for i in range(batches_created):
            batch_name = 'spriteccbs_part'+str(i+1)+'.cel'
            cmd += ' ' + temp_dir + os.sep + batch_name
        cmd += ' > ' + out + os.sep + 'spriteccbs.cel'
        os.system(cmd)
    shutil.rmtree(temp_dir)

# APP START ------------------------------------------------------------------------- #

arg_parser = argparse.ArgumentParser()
arg_parser.add_argument('-d', dest='root', type=str, help='Path to root sprite directory')
arg_parser.add_argument('-o', dest='out', type=str, help='Path to save master ccb file to')
args = arg_parser.parse_args()

try:
    if args.root == None:
        raise Exception("missing -d flag")
    
    if args.out == None:
        raise Exception("missing -o flag")
    
    if Path(args.root).is_dir() == False:
        raise Exception("invalid source directory path")
    
    if Path(args.out).is_dir() == False:
        raise Exception("invalid save directory")

    # clean up paths
    args.root = os.path.abspath(args.root)
    args.out = os.path.abspath(args.out)

    for dir in source_directories:
        dir_path = args.root + os.sep + dir 
        gather_images(dir_path)

    make_temp_dir()

    convert_images()

    build_cel_list(args.out)

    dump_cel_list()

    print("done")
except Exception as e:
    print("Fatal error:", e)
