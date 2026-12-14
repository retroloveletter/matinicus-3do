
# Erick Marquez 23-Jan-2025
# usage example: python make-texccbs.py -d ../assets/textures -o ../takeme/Assets
# any changes in the names/ordering of files in the source directory requires code change in textures.h and
# in wad converter to match.
# i.e., the order this script processes files needs to match both places
# texture bmp index numbers in the filename must be sequential, otherwise map converter will fail to map it correctly (don't skip indices in filenames!)

import os
import filetype
import shutil
import argparse
from pathlib import Path
import json 
import re

class Tex_map:
    def __init__(self, tex_id):
        self.texture_id = tex_id
        self.cels = [None] * 2

tex_map_dict = {}
temp_dir = None
# image_list = []
cel_list = []
jdata = None

''' A place to fiddle '''
def make_temp_dir():
    global temp_dir
    temp_dir = os.path.dirname(os.path.realpath(__file__)) + os.sep + 'tmp'
    os.makedirs(temp_dir)

def dump_textures_debug():
    global tex_map_dict

    for key, value in tex_map_dict.items():
        print(value.texture_id)
        for m in value.cels:
            if m != None:
                print('\t',m)

''' Gather up all bmp files to convert '''
def gather_textures():
    # global image_list
    global jdata
    global tex_map_dict 

    # assets = jdata['texture_map']
    asset_dir = jdata['texture_assets']

    print(f"working directory \"{asset_dir}\"")
    '''
    for asset in assets:
        for i in range(3):            
            path = asset_dir + os.sep + asset + '_' + str(i) + '.bmp'
            image_list.append(path)  
    '''
    for filename in sorted(os.listdir(asset_dir)):
        abs_path = asset_dir + os.sep + filename

        # skip folders
        if os.path.isdir(abs_path):
            continue 

        # check mime type
        try:
            kind = filetype.guess(abs_path)
            if kind.mime == 'image/bmp':
                # valid texture 

                # extract texture id and mipmap number
                pattern = r"^(T[0-9]+)_([0-9]+)\.bmp"
                matches = re.search(pattern, filename)
                
                tex_id = matches.group(1)
                mipmap = matches.group(2)

                # does this id exist yet?
                if tex_id not in tex_map_dict:                  
                    # not yet
                    tm = Tex_map(tex_id)
                    tex_map_dict[tex_id] = tm

                # check if we already have this mipmap
                if tex_map_dict[tex_id].cels[int(mipmap)] == None:
                    tex_map_dict[tex_id].cels[int(mipmap)] = abs_path

        except Exception as e:
            print(str(e))       
    print() 

''' Convert gathered bmp files to 3DO cel files '''
def convert_textures():
    # global image_list
    global temp_dir
    global cel_list
    global tex_map_dict

    if temp_dir == None:
        raise Exception("no temp dir found")
    # for image in image_list:
    for key, value in tex_map_dict.items():
        for m in value.cels:
            if m is not None:
                dest = temp_dir + os.sep + os.path.basename(m) + '.cel'
                # print(dest)
                cmd = "3it to-cel --bpp 4 --coded true --ccb-alsc set --packed false " + m + " -o " + dest
                os.system(cmd)
                cel_list.append(dest)

''' Create single concatenated cel list from all created cel files '''
def build_cel_list():
    global cel_list
    global temp_dir
    global jdata

    print(f"concatenating {len(cel_list)} cel files")

    out = jdata['takeme'] + os.sep + 'Assets' 

    print("saving cel list to", out)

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
            cmd += ' > ' + temp_dir + os.sep + 'part'+str(batches_created)+'.cel'
            os.system(cmd)
    
     # now join all parts 
    if batches_created == 1:
        # simple case 
        shutil.move(temp_dir + os.sep + 'part1.cel', out + os.sep + 'texccbs.cel')
    else:
        # join them all
        cmd = 'type'
        for i in range(batches_created):
            batch_name = 'part'+str(i+1)+'.cel'
            cmd += ' ' + temp_dir + os.sep + batch_name
        cmd += ' > ' + out + os.sep + 'texccbs.cel'
        os.system(cmd)
    shutil.rmtree(temp_dir)


def load_config():
    global jdata 

    tools_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    config_file = tools_dir + os.sep + 'config.json'
    with open(config_file) as f:
        jdata = json.load(f)       

def tex_id_to_index(id):
    pattern = r"^T([0-9]+)"
    matches = re.search(pattern, id)
    index = matches.group(1)
    # strip leading zeroes
    index = str(int(index))
    index = int(index)
    return(index)

def update_eng_file():
    global jdata
    global tex_map_dict

    texture_count = len(tex_map_dict)
    cfile = jdata['src'] + os.sep + 'textures.h'
    # update textures.h

    print("update", cfile)

    fout = open(cfile, "w")

    #water_texture = jdata['water_texture']
    # get index from texture string
    #water_texture_index = jdata['texture_map'].index(water_texture)

    tex_ani = jdata['texture_animation']

    content = "// do not update this file manually\n" \
        "// this file is updated by build_texccbs.py\n\n" \
        "#ifndef TEXTURES_H\n" \
        "#define TEXTURES_H\n\n" \
        "#define MAX_BASE_TEXTURES "+str(texture_count)+"\n" \
        "#define MAX_TEXTURE_ANI "+str(len(tex_ani))+"\n" \
        "#define TEXTURE_TRANS_PIXC "+jdata['texture_trans_pixc']+"\n" \
        "#define MAX_TEXTURE_ANI_FRAMES 3\n\n" \
        "#endif // TEXTURES_H\n"

    fout.write(content)
    fout.close()

    # update textures.c
    cfile = jdata['src'] + os.sep + 'textures.c'
    print("update", cfile)

    # scan file until swap comment is found
    # generate code underneath this line
    content = ""
    with open(cfile, 'r') as fin:
        file_lines = fin.readlines()
        for line in file_lines:
            content += line
            if "[SWAP]" in line:
                # found swap point
                content += "\n"
                break

    # gen dynamic code 

    # texture animation
    content += "void init_texture_ani(void)\n{\n"

    ani_counter = 0
    for record in tex_ani:
        tindex = tex_id_to_index(record['entry'])
        
        if len(record['frames']) > 3:
            print("Error: Max texture animation frames is 3")

        content += f"\ttexture_ani[{ani_counter}].frame_count = {len(record['frames'])};\n"
        content += f"\ttexture_ani[{ani_counter}].frame_index = 0;\n"
        content += f"\ttexture_ani[{ani_counter}].texture_map_p = &texture_map[{tindex}];\n"
        content += f"\ttexture_ani[{ani_counter}].og = texture_map[{tindex}];\n"

        for i, key in enumerate(record['frames']):
            tindex = tex_id_to_index(key)
            content += f"\ttexture_ani[{ani_counter}].frames[{i}] = {tindex};\n"            

        ani_counter = ani_counter + 1

    content += "}\n\n"

    # translucency
    
    content += "void set_texture_trans(void)\n{"
    for record in jdata['texture_trans']:
        tindex = tex_id_to_index(record)
        tex = tex_map_dict[record]

        if tex.cels[0] is not None:
            content += f"\n\ttexture_map[{tindex}]->cels[0]->ccb_PIXC = TEXTURE_TRANS_PIXC;\n"

        if tex.cels[1] is not None:
            content += f"\ttexture_map[{tindex}]->cels[1]->ccb_PIXC = TEXTURE_TRANS_PIXC;\n"

    content += "\n}\n\n"

    # texture loading

    content += "void load_textures(void)\n{\n"

    content += "\tuint32 i;\n"
    content += "\tCCB *ccb;\n\n"

    content += "\ttexture_map = (texture_tpp) AllocMem(sizeof(texture_tpp) * MAX_BASE_TEXTURES, MEMTYPE_DRAM);\n\n"    

    content += "\t// grab concatenated ccb file\n"
    content += "\ttexccbs = load_cel(\"Assets/texccbs.cel\", MEMTYPE_VRAM);\n"

    content += "\tASSERT(texccbs, \"Unable to locate texccbs.\");\n\n" 

    content += "\tccb = texccbs;\n\n"

    content += "\ttextures = (texture_tp) AllocMem(sizeof(texture_t) * MAX_BASE_TEXTURES, MEMTYPE_DRAM);\n"
    content += "\tmemset((void*)textures, 0, sizeof(texture_t) * MAX_BASE_TEXTURES);\n\n"

    content += "\tfor (i = 0; i < MAX_BASE_TEXTURES; i++)\n"
    content += "\t{\n"
    content += "\t\ttexture_map[i] = &textures[i];\n"
    content += "\t}\n\n"

    '''
    content += "\tfor (i = 0; i < MAX_BASE_TEXTURES; i++)\n\t{\n"
    content += "\t\ttexture_map[i] = (texture_tp) AllocMem(sizeof(texture_t), MEMTYPE_DRAM);\n"
    content += "\t\tmemset((void*)texture_map[i], 0, sizeof(texture_t));\n"    
    content += "\t}\n\n"
    '''

    content += "\t// THIS IS GENERATED FROM CODE, DON'T TOUCH THIS FUNCTION\n"
    for index, (key, value) in enumerate(tex_map_dict.items()):
        content += "\tASSERT(ccb, \"Tex ccb valid\"); "
        content += "ASSERT(IS_POW2(ccb->ccb_Width), \"psizew\"); "
        content += "ASSERT(IS_POW2(ccb->ccb_Height), \"psizeh\"); "
        content += "FastMapCelInit(ccb); "
        content += "ccb->ccb_Flags &= ~CCB_BGND; ccb->ccb_Flags |= CCB_ALSC; "
        content += f"texture_map[{index}]->cels[0] = ccb;\tccb = ccb->ccb_NextPtr;\n"
        # check for mipmap
        if value.cels[1]:
            content += "\t// <-- mipmap start -->\n"
            content += "\tASSERT(ccb, \"Tex ccb valid\"); "
            content += "ASSERT(IS_POW2(ccb->ccb_Width), \"psizew\"); "
            content += "ASSERT(IS_POW2(ccb->ccb_Height), \"psizeh\"); "
            content += "FastMapCelInit(ccb); "
            content += "ccb->ccb_Flags &= ~CCB_BGND; ccb->ccb_Flags |= CCB_ALSC; "
            content += f"texture_map[{index}]->cels[1] = ccb;\tccb = ccb->ccb_NextPtr;\n"
            content += "\t// <-- mipmap end -->\n"            

    content += "\t// Next ccb should now be null if entire set was non-corrupted.\n"
    content += "\tASSERT(!ccb, \"Invalid tex list\");\n\n"

    content += "\tinit_texture_ani();  // body created via script and json file\n"
    content += "\tset_texture_trans(); // body created via script and json file\n"
    content += "\tfinalize_textures();\n"

    content += "}\n\n"

    # write it all back
    fout = open(cfile, "w")
    fout.write(content)
    fout.close()

# APP START ------------------------------------------------------------------------- #

#arg_parser = argparse.ArgumentParser()
#arg_parser.add_argument('-d', dest='dir', type=str, help='Path to read bitmaps')
#arg_parser.add_argument('-o', dest='out', type=str, help='Path to save ccbs')
#args = arg_parser.parse_args()

try:
    load_config()

    gather_textures()

    # dump_textures_debug()

    make_temp_dir()

    convert_textures()

    build_cel_list()

    update_eng_file()
except Exception as e:
    print("Fatal error:", e)
