# this runs after wads are converted
# it will do any final post processing needs when maps change, such as update
# world teleports

import os 
import json 

def load_config():
    tools_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    config_file = tools_dir + os.sep + 'tools' + os.sep + 'config.json'
    with open(config_file) as f:
        jdata = json.load(f)
    return jdata


print("Begin map post processor.")

jdata = load_config()
print("JSON loaded.")

cfile = jdata['src'] + os.sep + 'map_config.h'

print("Writing to", cfile)

fout = open(cfile, "w")

pits = jdata['teleport_pits']

content = "// do not update this file manually\n" \
    "// this file is updated by map-updates.py\n\n" \
    "#ifndef MAP_UPDATES_H\n" \
    "#define MAP_UPDATES_H\n\n" \
    "#define TELEPORT_PIT_COUNT "+str(len(pits))+"\n\n"

map_nums = []
spawn_px = []
spawn_pz = []
spawn_pa = []

for pit in pits:
    map_nums.append(pit["map_num"])
    spawn_px.append(pit["player_x"])
    spawn_pz.append(pit["player_z"])
    spawn_pa.append(pit["player_angle"])

if len(map_nums) > 0:
    content += "// These are tables. Each index will access the same record across them.\n"

    content += "static unsigned char tpit_map_nums[TELEPORT_PIT_COUNT] = {"
    for i in range(len(map_nums)):
        content += str(map_nums[i])
        if i + 1 < len(map_nums):
            content += ","
        else:
            content += "};\n"

    content += "static frac16 tpit_spawn_px[TELEPORT_PIT_COUNT] = {"
    for i in range(len(spawn_px)):
        content += str(spawn_px[i])
        if i + 1 < len(spawn_px):
            content += ","
        else:
            content += "};\n"

    content += "static frac16 tpit_spawn_pz[TELEPORT_PIT_COUNT] = {"
    for i in range(len(spawn_pz)):
        content += str(spawn_pz[i])
        if i + 1 < len(spawn_pz):
            content += ","
        else:
            content += "};\n"

    content += "static frac16 tpit_spawn_pa[TELEPORT_PIT_COUNT] = {"
    for i in range(len(spawn_pa)):
        content += str(spawn_pa[i])
        if i + 1 < len(spawn_pa):
            content += ","
        else:
            content += "};\n"
else:
    content += "// There are no tables defined in JSON config.\n"

content += "\n#endif // MAP_UPDATES_H\n"

fout.write(content)
fout.close()

print("Done.")