
'''
Erick Marquez - June 19th 2024

This class serves to hold original DOOM PWAD formatted data. It is used by a
data converter in order to prep the relevant data needed for the 3DO engine.
This is just a data container and is meant to be "dumb". Do with the data as
you wish.

UDB version used during development = v3.0.0.4171 (b36c14a) onwards.
'''

from util import *
import math 

################################ SUPPORT CLASSES BEGIN ################################

class Header:
    def __init__(self, num_lumps, dir_pos):
        self.num_lumps = num_lumps
        self.dir_pos = dir_pos   

class Node:
    def __init__(self, args):
        self.x_line_start = args['x_line_start']
        self.y_line_start = args['y_line_start'] 
        self.x_change = args['x_change'] 
        self.y_change = args['y_change'] 
        self.right_bb = args['right_bb'] 
        self.left_bb = args['left_bb'] 
        self.right_child = args['right_child'] 
        self.left_child = args['left_child']
        # if bits below are zero, value = subnode number 
        # else, number = subsector number
        # bits 0-14 of right/left child values hold the numbers
        self.right_child_sign_bit = self.right_child & 0x8000 # bit 15
        self.left_child_sign_bit = self.left_child & 0x8000 # bit 15        

class Seg:
    def __init__(self, args):
        self.begin_vert_num = args['begin_vert_num']
        self.end_vert_num = args['end_vert_num']
        self.angle = args['angle']
        self.linedef_num = args['linedef_num']
        self.direction = args['direction']
        self.offset = args['offset']

class Subsector:
    def __init__(self, seg_count, first_seg_num):
        self.seg_count = seg_count
        self.first_seg_num = first_seg_num

class Sector:
    def __init__(self, args):
        self.index = args['index']
        self.floor_height = args['floor_height']
        self.ceiling_height = args['ceiling_height']
        self.light_level = args['light_level']
        self.floor_tex = args['floor_tex']
        self.ceiling_tex = args['ceiling_tex']     
        self.tag_number = args['tag_number'] 
        self.special = args['special']

class Thing:
    def __init__(self, x, y, type, angle):
        self.x = x 
        self.y = y 
        self.type = type 
        self.angle = angle

class Sidedef:
    def __init__(self, sector_index, middle_texture, upper_texture, lower_texture):
        if middle_texture == "-":
            middle_texture = None 
        if upper_texture == "-":
            upper_texture = None 
        if lower_texture == "-":
            lower_texture = None 

        self.sector_index = sector_index
        self.middle_texture = middle_texture
        self.upper_texture = upper_texture 
        self.lower_texture = lower_texture

class Linedef:
    # self, index, vertex_start, vertex_end, twosided, front_sidedef, back_sidedef, special
    def __init__(self, args):
        self.index = args['index']
        self.vertex_start = args['vertex_start']
        self.vertex_end = args['vertex_end']
        self.twosided = args['twosided']
        self.front_sidedef = args['front_sidedef']
        self.front_sidedef_ref = None
        self.back_sidedef = args['back_sidedef']
        self.back_sidedef_ref = None
        self.special = args['special']
        self.tag = args['tag']

class Blockmap:
    class Block:
        def __init__(self):
            self.linedef_links = []
            # things are added on the engine side

    def __init__(self, width, height, x_origin, y_origin):
        print(f"create blockmap {width}x{height} at origin {x_origin} {y_origin}")
        self.width = width 
        self.height = height      
        self.x_origin = x_origin
        self.y_origin = y_origin  
        self.blocks = []

    def add_block(self, linedef_links):
        block = self.Block()
        for link in linedef_links:
            block.linedef_links.append(link)
        self.blocks.append(block)    

################################# SUPPORT CLASSES END #################################

class DoomWad:
    ACTION_TELEPORT_WR = 97
    ACTION_TELEPORT_W1 = 39
    ACTION_TELEPORT_W1_MO = 125
    ACTION_TELEPORT_WR_MO = 126
    ACTION_W1_LIFT_LOWER_WAIT_RAISE = 10
    
    THING_PLAYER_1 = 1
    THING_RED_KEY = 13
    THING_BLUE_KEY = 5
    THING_YELLOW_KEY = 6
    THING_RED_SKULL_KEY = 38
    THING_IMP = 3001
    THING_TELEPORT_D = 14
    THING_CACODEMON = 3005
    THING_LSOUL = 3006
    THING_SHOTGUN = 2001
    THING_MACHINEGUN = 2002
    THING_CHAINSAW = 2005
    THING_MEDKIT = 2012
    THING_DEMON = 3002
    GREEN_ARMOR = 2018
    CELL_CHARGE = 2047
    THING_BFG = 2006
    THING_PLASMA = 2004
    THING_BLUE_ARMOR = 2019
    THING_FORMER_HUMAN = 3004
    THING_AMMO_CLIP = 2007
    THING_SPECTRE = 58
    THING_BARON = 3003    
    THING_CANDLE = 34
    THING_CACODEMON = 3005
    THING_CANDELABRA = 35
    THING_IMPALED_HUMAN = 25
    THING_DEAD_PLAYER = 15

    def __init__(self, wad_path):
        ''' Constructor '''
        #print("\nOpening DOOM WAD \"", wad_path,"\"\n", sep='')

        with open(wad_path, 'rb') as file_handle:
            self.wad_buffer = file_handle.read()        
        
        self.header = None
        self.blockmap = None
        self.reject_table = []
        self.sectors = []
        self.linedefs = [] 
        self.sidedefs = []
        self.vertices = []
        self.things = []        
        self.subsectors = []
        self.segs = []
        self.nodes = []

        self.parse_header()
        self.parse_lumps()  # relies on lump defs
        self.link_refs()    # connect data associations
  
    # -------------------------------------- Helpers ------------------------------------- #    

    def get_vertex(self, vertex_index):
        if vertex_index >= len(self.vertices):
            return None
        return self.vertices[vertex_index]

    def vertex_to_index(self, x, y):
        vertex_index = -1
        for i in range(len(self.vertices)):
            vertex = self.vertices[i]
            if vertex.x == x and vertex.y == y:
                vertex_index = i 
                break                
        return vertex_index

    def add_vertex(self, x, y):
        self.vertices.append(Vertex2(x, y))
        return (len(self.vertices) - 1)

    def read_bytes_int(self, offset, num_bytes, s=True):
        ''' Read bytes as integer from WAD binary data buffer '''
        return int.from_bytes(self.wad_buffer[offset:offset+num_bytes], "little", signed=s)
    
    def read_bytes_ascii(self, offset, num_bytes):
        ''' Read bytes as string of ascii characters from WAD binary data buffer '''
        trim_index = offset
        for c in self.wad_buffer[offset:offset+num_bytes]:
            if c == 0x00: # string is padded with these.. it was messing up hasattr()
                break 
            else:
                trim_index += 1
        return self.wad_buffer[offset:trim_index].decode('ascii')       

    def get_parted_linedefs(self, sector_index):
        pass

    def get_sector_linedefs(self, sector_index):
        ret = []
        sector = self.sectors[sector_index]
        for ldef in self.linedefs:
            if ldef.front_sidedef >= 0 and ldef.front_sidedef < len(self.sidedefs):
                if self.sidedefs[ldef.front_sidedef].sector_index == sector.index:
                    ret.append(ldef)
        return ret     
    
    def get_all_sector_linedefs(self, sector_index):
        ret = []
        sector = self.sectors[sector_index]
        for ldef in self.linedefs:
            if ldef.front_sidedef >= 0 and ldef.front_sidedef < len(self.sidedefs):
                if self.sidedefs[ldef.front_sidedef].sector_index == sector.index:
                    ret.append(ldef)
            if ldef.back_sidedef >= 0 and ldef.back_sidedef < len(self.sidedefs):
                if self.sidedefs[ldef.back_sidedef].sector_index == sector.index:
                    ret.append(ldef)
        return ret     
    
    def get_sector_sidedefs(self, sector_index):
        ret = []
        sector = self.sectors[sector_index]
        for sdef in self.sidedefs:
            if sdef.sector_index == sector_index:
                ret.append(sdef)
        return ret      
    
    def add_sidedef(self, sector_index, middle_texture, upper_texture, lower_texture):
        self.sidedefs.append(Sidedef(sector_index, middle_texture, upper_texture, lower_texture))
        return (len(self.sidedefs)-1) # return index to this new entry for caller

    def add_linedef(self, args):
        args['index'] = len(self.linedefs)
        self.linedefs.append(Linedef(args))
        return (len(self.linedefs)-1) # return index to this new entry for caller

    # ----------------------------------- Data parsers ----------------------------------- #

    def parse_header(self):
        ''' Parse WAD header '''
        num_lumps = self.read_bytes_int(4, 4)
        dir_pos = self.read_bytes_int(8, 4)
        self.header = Header(num_lumps, dir_pos)        

    def parse_lumps(self):
        ''' Use WAD directory to parse data from relevant lumps '''
        if self.header == None:
            print("Can't parse lumps with no parsed header!")
            return 
        
        offset = self.header.dir_pos        
        for i in range (self.header.num_lumps):
            lump_pos = self.read_bytes_int(offset, 4)
            lump_bytes = self.read_bytes_int(offset+4, 4)
            lump_name = self.read_bytes_ascii(offset+8, 8)
            # call function via reflection
            callable_name = "parse_lump_" + lump_name.lower().strip()    

            # print(callable_name) 
            
            if hasattr(DoomWad, callable_name) and callable(getattr(DoomWad, callable_name)):
                parse_func = getattr(DoomWad, callable_name)
                parse_func(self, lump_pos, lump_bytes)
            offset += 16                         

    def parse_lump_nodes(self, lump_pos, lump_bytes):
        print("lump nodes bytes", lump_bytes)
        offset = lump_pos
        for i in range(int(lump_bytes / 28)):
            right_bb = [
                self.read_bytes_int(offset+8, 2),
                self.read_bytes_int(offset+10, 2),
                self.read_bytes_int(offset+12, 2),
                self.read_bytes_int(offset+14, 2),
            ]

            left_bb = [
                self.read_bytes_int(offset+16, 2),
                self.read_bytes_int(offset+18, 2),
                self.read_bytes_int(offset+20, 2),
                self.read_bytes_int(offset+22, 2),
            ]
            
            args = {
                'x_line_start': self.read_bytes_int(offset+0, 2),
                'y_line_start': self.read_bytes_int(offset+2, 2),
                'x_change': self.read_bytes_int(offset+4, 2), 
                'y_change': self.read_bytes_int(offset+6, 2), 
                'right_bb': right_bb, 
                'left_bb': left_bb,
                'right_child': self.read_bytes_int(offset+24, 2),
                'left_child': self.read_bytes_int(offset+26, 2)
            }

            self.nodes.append(Node(args))
            offset += 28        

    def parse_lump_segs(self, lump_pos, lump_bytes):
        offset = lump_pos 
        for i in range(int(lump_bytes / 12)):
            args = {
                'begin_vert_num': self.read_bytes_int(offset+0, 2),
                'end_vert_num': self.read_bytes_int(offset+2, 2),
                'angle': self.read_bytes_int(offset+4, 2),
                'linedef_num': self.read_bytes_int(offset+6, 2),
                'direction': self.read_bytes_int(offset+8, 2),
                'offset': self.read_bytes_int(offset+10, 2)
            }
            self.segs.append(Seg(args))
            offset += 12

    def parse_lump_ssectors(self, lump_pos, lump_bytes):
        offset = lump_pos 
        for i in range(int(lump_bytes / 4)):
            seg_count = self.read_bytes_int(offset+0, 2) # how many segments in this subsector
            first_seg = self.read_bytes_int(offset+2, 2)
            self.subsectors.append(Subsector(seg_count, first_seg))
            offset += 4

    # will this always trigger after sectors are parsed?
    def parse_lump_reject(self, lump_pos, lump_bytes):
        # per WAD descriptions, bit count = ceil(s2/8)        
        reject_bit_count = math.ceil((len(self.sectors) ** 2) / 8)
        offset = lump_pos 
        for i in range(reject_bit_count):
            reject_byte = self.read_bytes_int(offset, 1, False)       
            self.reject_table.append(reject_byte) 
            # print(format(reject_byte, '08b') )
            # print(reject_byte)
            offset = offset + 1        

    def parse_lump_sectors(self, lump_pos, lump_bytes):
        offset = lump_pos 
        for i in range(int(lump_bytes / 26)):
            index = len(self.sectors)
            floor_height = self.read_bytes_int(offset, 2) 
            ceiling_height = self.read_bytes_int(offset+2, 2)
            floor_tex = self.read_bytes_ascii(offset+4, 4)
            ceiling_tex = self.read_bytes_ascii(offset+12, 4)
            light_level = self.read_bytes_int(offset+20, 2)
            special = self.read_bytes_int(offset+22, 2)
            tag_number = self.read_bytes_int(offset+24, 2)                    

            if ceiling_tex == "-":
                ceiling_tex = None
            if floor_tex == "-":
                floor_tex = None

            args = {
                'floor_height': floor_height,
                'floor_tex': floor_tex,
                'ceiling_tex': ceiling_tex,
                'ceiling_height': ceiling_height,
                'light_level': light_level,
                'index': index,
                'tag_number': tag_number,
                'special': special
            }

            self.sectors.append(Sector(args))
            offset += 26

    def parse_lump_blockmap(self, lump_pos, lump_bytes):
        x_grid_origin = self.read_bytes_int(lump_pos, 2)
        y_grid_origin = self.read_bytes_int(lump_pos+2, 2)
        n_cols = self.read_bytes_int(lump_pos+4, 2)
        n_rows = self.read_bytes_int(lump_pos+6, 2)
        n_blocks = n_cols * n_rows 
        
        self.blockmap = Blockmap(n_cols, n_rows, x_grid_origin, y_grid_origin)
        
        # start of blockmap offset table
        # there is one entry per block in the map (rows * cols)
        # each entry consumes 2 bytes and holds the starting offset to the block
        # the starting offset is relative to the start of the lump, times two
        offset = lump_pos + 8
        for i in range(n_blocks):            
            block_offset = self.read_bytes_int(offset, 2) * 2   # read from offset table  
            linedef_links = self.parse_block(lump_pos, block_offset) 
            self.blockmap.add_block(linedef_links)
            offset = offset + 2                                 # get next offset       

    def parse_lump_sidedefs(self, lump_pos, lump_bytes):
        offset = lump_pos
        for i in range(int(lump_bytes / 30)): # 4 bytes per xy pair
            sector_index = self.read_bytes_int(offset+28, 2)
            middle_texture = self.read_bytes_ascii(offset+20, 8)
            upper_texture = self.read_bytes_ascii(offset+4, 8)
            lower_texture = self.read_bytes_ascii(offset+12, 8)
            self.add_sidedef(sector_index, middle_texture, upper_texture, lower_texture)
            offset += 30    

    def parse_lump_linedefs(self, lump_pos, lump_bytes):
        offset = lump_pos 
        for i in range(int(lump_bytes / 14)):
            flags = self.read_bytes_int(offset+4, 2)

            args = {
                'vertex_start': self.read_bytes_int(offset, 2),
                'vertex_end': self.read_bytes_int(offset+2, 2),
                'twosided': True if (flags & 0x04) else False,
                'special': self.read_bytes_int(offset+6, 2),
                'tag': self.read_bytes_int(offset+8, 2),
                'front_sidedef': self.read_bytes_int(offset+10, 2),
                'back_sidedef': self.read_bytes_int(offset+12, 2)
            }           

            self.add_linedef(args)

            offset += 14

    def parse_lump_vertexes(self, lump_pos, lump_bytes):
        offset = lump_pos
        for i in range(int(lump_bytes / 4)): # 4 bytes per xy pair
            x = self.read_bytes_int(offset, 2)
            y = self.read_bytes_int(offset+2, 2)
            self.add_vertex(x, y)
            offset += 4

    def parse_lump_things(self, lump_pos, lump_bytes):
        offset = lump_pos
        for i in range(int(lump_bytes / 10)):
            x = self.read_bytes_int(offset, 2)
            y = self.read_bytes_int(offset+2, 2)
            type = self.read_bytes_int(offset+6, 2)
            angle = self.read_bytes_int(offset+4, 2)   
            self.things.append(Thing(x, y, type, angle))       
            offset += 10

    def link_ref(self, ldef):
        if ldef.front_sidedef >= 0:
            ldef.front_sidedef_ref = self.sidedefs[ldef.front_sidedef]   
        if ldef.back_sidedef >= 0:
            ldef.back_sidedef_ref = self.sidedefs[ldef.back_sidedef]

    def link_refs(self):
        for sector in self.sectors:
            linedefs = self.get_sector_linedefs(sector.index)            
            for ldef in linedefs:
                self.link_ref(ldef)

    # --------------------------------- Converter calls ---------------------------------- #

    def scale_data(self, scale_factor):
        # blockmap 
        if self.blockmap is not None:
            self.blockmap.x_origin = self.blockmap.x_origin * scale_factor
            self.blockmap.y_origin = self.blockmap.y_origin * scale_factor

        # vertices
        for vertex in self.vertices:
            vertex.x = vertex.x * scale_factor
            vertex.y = vertex.y * scale_factor        

        # sectors
        for sector in self.sectors:
            sector.ceiling_height = sector.ceiling_height * scale_factor
            sector.floor_height = sector.floor_height * scale_factor

        # things 
        for thing in self.things:
            thing.x = thing.x * scale_factor
            thing.y = thing.y * scale_factor

    # ---------------------------------- Verbose calls ----------------------------------- #
    def print_block(self, i, lump_offset, block_offset):
        print("print block at", i)
        skip = 2
        while True:
            block_entry = self.read_bytes_int(lump_offset+block_offset+skip, 2)
            
            print(f"\t{block_entry}")
            skip = skip + 2

            if block_entry == -1:                
                break

    def parse_block(self, lump_offset, block_offset):
        linedef_links = []
        skip = 2 # skip first entry, it will be zero
        while True:
            link = self.read_bytes_int(lump_offset+block_offset+skip, 2)
            if link == -1:
                break # nothing left
            # add it 
            linedef_links.append(link)
            skip = skip + 2

        return(linedef_links)

    def print(self):
        self.print_header()
        self.print_globals()
        self.print_sectors()
        self.print_blockmap()

    def print_header(self):
        print("Lumps in file", self.header.num_lumps)
        print("Directory position in bytes", self.header.dir_pos)

    def print_globals(self):
        print("\n[VERTICES]\n")
        for vertex in self.vertices:
            print(vertex.x,", ", vertex.y, sep='')
        print()

    def print_sectors(self):
        for index in range(len(self.sectors)):
            self.print_sector(self.sectors[index])    
        print("--------------------------------------------------------------\n")

    def print_blockmap(self):
        print("-------------------------- BLOCKMAP --------------------------\n")
        if self.blockmap is None:
            print("Blockmap empty")
            return 
        print(f"Size {self.blockmap.width}x{self.blockmap.height}")
        print(f"Origin {self.blockmap.x_origin} {self.blockmap.y_origin}")             
        for i in range(len(self.blockmap.blocks)):
            block = self.blockmap.blocks[i]
            print("block", i)
            for link in block.linedef_links:
                print(f"{link},", end='')
            print()


    def print_sector(self, sector):
        print("-------------------------- SECTOR", sector.index, "--------------------------\n")
        print("Floor Height", sector.floor_height)
        print("Ceiling Height", sector.ceiling_height)
        print("Light Level", sector.light_level)
        print("Floor texture", sector.floor_tex)                
        print("Ceiling texture", sector.ceiling_tex)

        print("\n[SIDEDEFS]\n")
        sidedefs = self.get_sector_sidedefs(sector.index)
        for sdef in sidedefs:
            print("Faces Sector", sdef.sector_index, ":Textures [U/M/L]", sdef.upper_texture, sdef.middle_texture, sdef.lower_texture)

        print("\n[LINEDEFS]\n")
        '''
        linedefs = self.get_sector_linedefs(sector.index)
        for ldef in linedefs:
            begin = self.vertices[ldef.vertex_start]
            end = self.vertices[ldef.vertex_end]

            if ldef.twosided:
                print("(Twosided)")
                print(f"\t({ldef.vertex_start}) {begin.x} {begin.y} => ({ldef.vertex_end}) {end.x} {end.y}")
                if ldef.front_sidedef_ref != None:
                    print("\tFront sidedef faces sector", ldef.front_sidedef_ref.sector_index, ":Textures [U/M/L]", ldef.front_sidedef_ref.upper_texture, \
                        ldef.front_sidedef_ref.middle_texture, ldef.front_sidedef_ref.lower_texture)
                if ldef.back_sidedef_ref != None:
                    print("\tBack sidedef faces sector", ldef.back_sidedef_ref.sector_index, ":Textures [U/M/L]", ldef.back_sidedef_ref.upper_texture, \
                        ldef.back_sidedef_ref.middle_texture, ldef.back_sidedef_ref.lower_texture)                    
            else:
                front_tex = ldef.front_sidedef_ref.middle_texture if ldef.front_sidedef_ref != None else "NONE"
                print(f"({ldef.vertex_start}) {begin.x} {begin.y} => ({ldef.vertex_end}) {end.x} {end.y} - Texture {front_tex}")
        print()
        '''
    
