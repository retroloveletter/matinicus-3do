'''
Erick Marquez
June-14-2024
Quick and dirty script to convert map data to my custom 3DO format.
Load PWADs created in Ultimate Doom Builder.
UDB version used during development = v3.0.0.4171 (b36c14a).
My 3DO engine uses the Left-Handed Coordinate System. The 'front' face
of each polygon is defined by its counter-clockwise vertex winding.
Texture names need to be 4 characters wide.
'''

import argparse
import math
import numpy as np
import copy
from doomwad import DoomWad
from util import *
import os 
import json 
import re

class Linedef_Part:
    def __init__(self, begin, end, ldef_ref):
        self.begin = begin 
        self.end = end
        self.ldef_ref = ldef_ref

class Quad:
    def __init__(self):
        self.vertices = [0] * 4
        self.ldef_index = -1

class ResourceFormatter:    
    UDB_TO_ENG_SCALE = 0.0625   # 1/4 scale - 64 UDB units equal 4 engine units
    ONE_F16 = 65536             # 2^16 for fixed point conversions
    MAX_ORTH_SEG_SIZE = 4 
    MAX_DIAG_SEG_SIZE = 2.82
    MAX_WALL_HEIGHT = 4
    MAX_SCRATCH_BUFFER_BYTES = 65536 # 64 KiB

    # all other flags are not needed during wad conversion
    SEC_FLAG_PARENT = 0x2    
    SEC_FLAG_REND_SORTED = 0x4
    SEC_FLAG_TINT = 0x100

    DOOR_TYPE_SIMPLE = 1004
    #DOOR_TYPE_H_1 = 1001
    #DOOR_TYPE_ROT = 1002
    #DOOR_TYPE_EVENT = 1003
    #DOOR_TYPES_BEGIN = 1000
    #DOOR_TYPES_END = 1003

    def __init__(self, doomwad):
        print("Creating 3DO Resource")
        self.doomwad = doomwad
        self.textures = []
        self.vertices3 = []      
        self.journals = []
        self.debug_sectors = []

    def get_texture_index(self, name):       
        try:    
            pattern = r"^T([0-9]+)"
            matches = re.search(pattern, name)                
            index = matches.group(1)
            # strip leading zeroes
            index = str(int(index))
            index = int(index)
        except:
            index = None 
        
        return(index)

    def load_config(self):
        tools_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        config_file = tools_dir + os.sep + 'config.json'
        with open(config_file) as f:
            self.jdata = json.load(f)
            # self.texture_map = self.jdata['texture_map']

    def format(self):
        self.load_config() 
        
        self.preprocess()
        self.process_sectors()    
        self.map_textures()  
        self.build_flats()
        self.build_volumes()

    def preprocess(self):
        self.doomwad.scale_data(self.UDB_TO_ENG_SCALE) # turn data into 1/16 scale
        for sector in self.doomwad.sectors:
            sector.flags = self.SEC_FLAG_PARENT
            sector.child_sectors = []
            sector.aabb = self.calc_sector_aabb(sector)        
            sector.world_center = Vertex2((sector.aabb.rect.x1+sector.aabb.rect.x2)/2, (sector.aabb.rect.y1+sector.aabb.rect.y2)/2)   
            sector.quads = []           

    def add_door_face(self, sector, x1, y1, x2, y2):
        vertex_start = self.doomwad.vertex_to_index(x1, y1)
        if vertex_start < 0:
            vertex_start = self.doomwad.add_vertex(x1, y1) 

        vertex_end = self.doomwad.vertex_to_index(x2, y2)
        if vertex_end < 0:
            vertex_end = self.doomwad.add_vertex(x2, y2)        

        # custom sidedef            
        sidedef_entry = self.doomwad.add_sidedef(sector.index, None, None, None) # door textures are handled by engine
        
        # create line definition
        args = {
            'vertex_start': vertex_start,
            'vertex_end': vertex_end,
            'twosided': False,
            'special': 3000,
            'tag': sector.index + 100,
            'front_sidedef': sidedef_entry,
            'back_sidedef': -1
        }

        #print("sector", sector.index)
        #print(args)

        ldef_index = self.doomwad.add_linedef(args)
        self.doomwad.link_ref(self.doomwad.linedefs[ldef_index])

        # we also need to add this linedef to the blockmap.
        # in order to simplify this process, we are going to use the same block
        # that the center of the sector is using.
        sector_center_x = sector.aabb.rect.x1 + sector.aabb.area_width / 2
        sector_center_y = sector.aabb.rect.y1 - sector.aabb.area_height / 2
        # calc blockmap position
        sector_center_x = sector_center_x - self.doomwad.blockmap.x_origin
        sector_center_y = sector_center_y - self.doomwad.blockmap.y_origin
        blockmap_x = int(sector_center_x / 8) # divide by 8 due to 1/16 scale
        blockmap_y = int(sector_center_y / 8)

        if blockmap_x < 0 or blockmap_x >= self.doomwad.blockmap.width or blockmap_y < 0 or blockmap_y >= self.doomwad.blockmap.height:
            print("Error! Cannot find blockmap home for new linedef. Index out of bounds", blockmap_x, blockmap_y)
        else: 
            blockmap_index = blockmap_y * self.doomwad.blockmap.width + blockmap_x
            self.doomwad.blockmap.blocks[blockmap_index].linedef_links.append(ldef_index)
    
    def add_texture(self, tex_name):
        if tex_name == None:
            return               
        
        # skip if texture is already in list
        if tex_name in self.textures:
            return
        
        # get current dictionary count
        texture_count = len(self.textures)
        self.textures.append(tex_name)

    def get_linedef_vector(self, ldef):
        v = [0] * 3
        v[0] = self.doomwad.vertices[ldef.vertex_end].x - self.doomwad.vertices[ldef.vertex_start].x
        v[1] = self.doomwad.vertices[ldef.vertex_end].y - self.doomwad.vertices[ldef.vertex_start].y
        v[2] = 0
        """
        print("line", self.doomwad.vertices[ldef.vertex_start].x, self.doomwad.vertices[ldef.vertex_start].y,\
                  "=>", self.doomwad.vertices[ldef.vertex_end].x, self.doomwad.vertices[ldef.vertex_end].y)
        print("vector", v[0], v[1], v[2]) 
        """
        return v

    def get_linedef_start(self, linedef):
        pos = Vertex2()
        pos.x = self.doomwad.vertices[linedef.vertex_start].x
        pos.y = self.doomwad.vertices[linedef.vertex_start].y
        return pos

    def get_linedef_end(self, linedef):
        pos = Vertex2()
        pos.x = self.doomwad.vertices[linedef.vertex_end].x
        pos.y = self.doomwad.vertices[linedef.vertex_end].y
        return pos

    def sector_has_inner_walls(self, sector):
        ret = False 
        linedefs = self.doomwad.get_sector_linedefs(sector.index)
        for i in range(len(linedefs)):
            # try and find a line that connects to this line
            start_pos = self.get_linedef_start(linedefs[i])

            for j in range(len(linedefs)):
                if i == j:
                    continue

                end_pos = self.get_linedef_end(linedefs[j])
                if end_pos.x == start_pos.x and end_pos.y == start_pos.y:
                    # found two vectors
                    # test winding order
                    # prior to data conversion outer linedefs are in cw 
                    # winding order while inner linedefs are in ccw 
                    # winding order
                    vector_a = self.get_linedef_vector(linedefs[i])            
                    vector_b = self.get_linedef_vector(linedefs[j])
                    vector_c = np.cross(vector_a, vector_b)
                    if vector_c[2] < 0:
                        #print("sector", sector.index, "contains inner walls")
                        ret = True
                        break # no need to keep testing
            if ret:
                break

        return ret

    """
    def print_sector_flags(self, sector):
        setting = "Yes" if (sector.flags & self.SEC_FLAG_OUTER) else "No"
        print("Outer:", setting)
        setting = "Yes" if (sector.flags & self.SEC_FLAG_REND_SORTED) else "No"
        print("Sort:", setting)
        setting = "Yes" if (sector.flags & self.SEC_FLAG_REND_FLAT) else "No"
        print("Render flat:", setting)
        setting = "Yes" if (sector.flags & self.SEC_FLAG_REND_INVERT) else "No"
        print("Render inverted:", setting)
        setting = "Yes" if (sector.flags & self.SEC_FLAG_REND_PROTRUDE) else "No"
        print("Render protruded:", setting)       
    """

    def map_textures(self):
        print("Mapping textures")
        # first add sector textures
        for sector in self.doomwad.sectors:
            self.add_texture(sector.floor_tex)
            if sector.ceiling_tex != None:
                self.add_texture(sector.ceiling_tex)

        # now add sidedef textures
        for sdef in self.doomwad.sidedefs:
            if sdef.middle_texture != None:   
                self.add_texture(sdef.middle_texture)
            if sdef.upper_texture != None:  
                self.add_texture(sdef.upper_texture)
            if sdef.lower_texture != None: 
                self.add_texture(sdef.lower_texture)           

    def vertex3_to_index(self, v3):
        vertex_index = -1
        for i in range(len(self.vertices3)):
            if self.vertices3[i].x == v3.x and self.vertices3[i].y == v3.y and self.vertices3[i].z == v3.z:
                vertex_index = i 
                break
        if vertex_index < 0:
            # add 
            self.vertices3.append(copy.deepcopy(v3))
            vertex_index = len(self.vertices3) - 1
        return vertex_index

    def build_volumes(self):
        print("Building 3D geometry")

        for sector in self.doomwad.sectors: # for each sector        

            # quad_count_begin = len(sector.quads) # to find out if we have any walls, this should be where they begin
            # sector.walls_begin = len(sector.quads) # it is possible that this sector won't have any walls
            
            build_sloped_floors = False if sector.special != 102 else True 

            for pldef in sector.parted_linedefs: # for each parted linedef
                fsdef = pldef.front_sidedef_ref
                bsdef = pldef.back_sidedef_ref
                
                if pldef.twosided == True:
                    if fsdef.middle_texture != None or bsdef.middle_texture != None:
                        sector.flags |= self.SEC_FLAG_REND_SORTED

                    if fsdef.lower_texture != None and bsdef.lower_texture != None:
                        print("Error, you have textures on both front and back lower sidedefs")
                        continue
                    
                    if fsdef.middle_texture != None:
                        current_height = self.doomwad.sectors[fsdef.sector_index].ceiling_height
                        y_base = self.doomwad.sectors[bsdef.sector_index].floor_height
                        quad_height = current_height - y_base                                                

                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, y_base, self.doomwad.vertices[pldef.vertex_start].y)
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, y_base, self.doomwad.vertices[pldef.vertex_end].y) 
                        p3 = Vertex3(p2.x, y_base + quad_height, p2.z)
                        p4 = Vertex3(p1.x, y_base + quad_height, p1.z)

                        #print(p1.x, p1.y, p1.z)
                        #print(p2.x, p2.y, p2.z)
                        #print(p3.x, p3.y, p3.z)
                        #print(p4.x, p4.y, p4.z)

                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)
                        
                        quad = self.create_quad(p1, p2, p3, p4, pldef.index)                                            
                        quad.texture = fsdef.middle_texture
                        self.tint_check(sector, quad.texture) 
                        sector.quads.append(quad)           
                    
                    if bsdef.middle_texture != None:
                        #current_height = self.doomwad.sectors[bsdef.sector_index].ceiling_height
                        # the above is a bug, we need the FRONT-side height
                        current_height = self.doomwad.sectors[fsdef.sector_index].ceiling_height
                        y_base = self.doomwad.sectors[bsdef.sector_index].floor_height
                        quad_height = current_height - y_base

                        #print("ceiling height", current_height)
                        #print("ybase", y_base)
                        #print("QUAD HEIGHT", quad_height)

                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, y_base, self.doomwad.vertices[pldef.vertex_end].y)
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, y_base, self.doomwad.vertices[pldef.vertex_start].y)
                        p3 = Vertex3(p2.x, y_base + quad_height, p2.z)
                        p4 = Vertex3(p1.x, y_base + quad_height, p1.z) 
                        
                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)      

                        quad = self.create_quad(p1, p2, p3, p4, pldef.index)                                              
                        quad.texture = bsdef.middle_texture
                        self.tint_check(sector, quad.texture) 
                        sector.quads.append(quad)                                       
                    

                    if fsdef.upper_texture != None:
                        # upper sector is sunken into its neighbor
                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, self.doomwad.sectors[bsdef.sector_index].ceiling_height, self.doomwad.vertices[pldef.vertex_start].y)
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, self.doomwad.sectors[bsdef.sector_index].ceiling_height, self.doomwad.vertices[pldef.vertex_end].y) 
                        p3 = Vertex3(p2.x, self.doomwad.sectors[fsdef.sector_index].ceiling_height, p2.z) 
                        p4 = Vertex3(p1.x, self.doomwad.sectors[fsdef.sector_index].ceiling_height, p1.z) 
                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)      
                                                
                        quad = self.create_quad(p1, p2, p3, p4)                                     
                        quad.texture = fsdef.upper_texture
                        self.tint_check(sector, quad.texture) 
                        sector.quads.append(quad)                      

                    if bsdef.upper_texture != None:
                        # upper sector is lower than its neighbor
                        #p1 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, self.doomwad.sectors[bsdef.sector_index].ceiling_height, self.doomwad.vertices[pldef.vertex_start].y)
                        #p2 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, self.doomwad.sectors[bsdef.sector_index].ceiling_height, self.doomwad.vertices[pldef.vertex_end].y) 
                        #p3 = Vertex3(p2.x, self.doomwad.sectors[fsdef.sector_index].ceiling_height, p2.z) 
                        #p4 = Vertex3(p1.x, self.doomwad.sectors[fsdef.sector_index].ceiling_height, p1.z) 
                        
                        #print("start")
                        #print(self.doomwad.vertices[pldef.vertex_start].x, self.doomwad.vertices[pldef.vertex_start].y)
                        #print("end")
                        #print(self.doomwad.vertices[pldef.vertex_end].x, self.doomwad.vertices[pldef.vertex_end].y)

                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, self.doomwad.sectors[fsdef.sector_index].ceiling_height, self.doomwad.vertices[pldef.vertex_end].y) 
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, self.doomwad.sectors[fsdef.sector_index].ceiling_height, self.doomwad.vertices[pldef.vertex_start].y) 
                        p3 = Vertex3(p2.x, self.doomwad.sectors[bsdef.sector_index].ceiling_height, p2.z)
                        p4 = Vertex3(p1.x, self.doomwad.sectors[bsdef.sector_index].ceiling_height, p1.z) 

                        #print(p1.x, p1.y, p1.z)
                        #print(p2.x, p2.y, p2.z)
                        #print(p3.x, p3.y, p3.z)
                        #print(p4.x, p4.y, p4.z)
                        #print()

                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)      

                        quad = self.create_quad(p1, p2, p3, p4)                                     
                        quad.texture = bsdef.upper_texture
                        self.tint_check(sector, quad.texture) 
                        sector.quads.append(quad)    

                    if fsdef.lower_texture != None:
                        # sector is sunken into its neighbor
                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, self.doomwad.sectors[fsdef.sector_index].floor_height, self.doomwad.vertices[pldef.vertex_start].y)
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, self.doomwad.sectors[fsdef.sector_index].floor_height, self.doomwad.vertices[pldef.vertex_end].y) 
                        p3 = Vertex3(p2.x, self.doomwad.sectors[bsdef.sector_index].floor_height, p2.z) 
                        p4 = Vertex3(p1.x, self.doomwad.sectors[bsdef.sector_index].floor_height, p1.z)                         
                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)   
                        quad = self.create_quad(p1, p2, p3, p4, pldef.index)       
                        quad.texture = fsdef.lower_texture       
                        self.tint_check(sector, quad.texture)                  
                        sector.quads.append(quad)                                            

                    if bsdef.lower_texture != None:
                        # lower sector is raised over its neighbor
                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, self.doomwad.sectors[fsdef.sector_index].floor_height, self.doomwad.vertices[pldef.vertex_start].y)
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, self.doomwad.sectors[fsdef.sector_index].floor_height, self.doomwad.vertices[pldef.vertex_end].y) 
                        p3 = Vertex3(p2.x, self.doomwad.sectors[bsdef.sector_index].floor_height, p2.z) 
                        p4 = Vertex3(p1.x, self.doomwad.sectors[bsdef.sector_index].floor_height, p1.z) 

                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)      

                        # quad = self.create_quad(p1, p2, p3, p4)    
                        quad = self.create_quad(p3, p4, p1, p2, pldef.index)  # fix texture orientation                            
                        quad.texture = bsdef.lower_texture
                        self.tint_check(sector, quad.texture) 
                        sector.quads.append(quad)                          
                else:  
                    #
                    # START OF REGULAR WALLS
                    #                  
                    if fsdef.middle_texture != None or pldef.special == 3000:
                        current_height = sector.ceiling_height
                        y_base = sector.floor_height
                        quad_height = current_height - y_base

                        # this will end up building CCW for outside walls
                        # and CW for inside walls.                                           

                        # floor point 1
                        p1 = Vertex3(self.doomwad.vertices[pldef.vertex_start].x, y_base, self.doomwad.vertices[pldef.vertex_start].y)
                        # floor point 2
                        p2 = Vertex3(self.doomwad.vertices[pldef.vertex_end].x, y_base, self.doomwad.vertices[pldef.vertex_end].y) 
                        # ceiling point 1
                        p3 = Vertex3(p2.x, y_base + quad_height, p2.z)
                        # ceiling point 2
                        p4 = Vertex3(p1.x, y_base + quad_height, p1.z)
                       
                        if build_sloped_floors:
                            if fsdef.sector_index == sector.index:
                                # this is a wall that needs to be adjusted
                                # we need to find the linedef that points to the neighbor to grab the floor height
                                for pldef2 in sector.parted_linedefs:
                                    if pldef2.back_sidedef_ref is not None and pldef2.back_sidedef_ref.sector_index != sector.index:
                                        # found it

                                        # get line vector
                                        line_start = self.doomwad.vertices[pldef2.vertex_start]
                                        #line_end = self.doomwad.vertices[pldef2.vertex_end] 

                                        #vx = line_end.x - line_start.x 
                                        #vy = line_end.y - line_start.y
                                        #nx = vy
                                        #ny = -vx if vx != 0 else 0

                                        #if nx == 0: # hallway runs vertically                                          
                                        if p2.z == line_start.y or p2.x == line_start.x:
                                            p2.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].floor_height                                                    
                                            p3.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].ceiling_height
                                        else:
                                            p1.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].floor_height
                                            p4.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].ceiling_height   
                                        '''                                                                                 
                                        else: # hallway runs horizontally
                                            if p2.x == line_start.x:
                                                p2.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].floor_height
                                                p3.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].ceiling_height
                                            else:
                                                p1.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].floor_height
                                                p4.y = self.doomwad.sectors[pldef2.back_sidedef_ref.sector_index].ceiling_height
                                        '''
                                        break

                        p1 = self.vertex3_to_index(p1)
                        p2 = self.vertex3_to_index(p2)
                        p3 = self.vertex3_to_index(p3)
                        p4 = self.vertex3_to_index(p4)

                        quad = self.create_quad(p1, p2, p3, p4, pldef.index)                                              
                        quad.texture = fsdef.middle_texture
                        self.tint_check(sector, quad.texture) 
                        sector.quads.append(quad)
                    
                        y_base += quad_height
                        current_height -= quad_height

            '''
            ldefs = self.doomwad.get_sector_linedefs(sector.index)
            for ldef in ldefs:
                if ldef.special == 700:
                    ldef.special = 0 # remove, editor flag only
                    if ldef.front_sidedef_ref is not None and ldef.back_sidedef_ref is not None:
                        pool_sector = self.doomwad.sectors[ldef.front_sidedef_ref.sector_index]    
                        pool_sector.special = 100
                        bridge_sector = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index]      
                        for i in range(pool_sector.floor_count):
                            floor_quad = pool_sector.quads[i]
                            skim_quad = copy.deepcopy(floor_quad)
                            skim_quad.texture = self.jdata['water_texture']
                            # raise height
                            skim_height = bridge_sector.floor_height - 0.25
                            for i in range(4):
                                vert = Vertex3(self.vertices3[skim_quad.vertices[i]].x, skim_height, self.vertices3[skim_quad.vertices[i]].z)
                                vert = self.vertex3_to_index(vert)
                                skim_quad.vertices[i] = vert
                            pool_sector.quads.append(skim_quad)   
                        pool_sector.floor_count = pool_sector.floor_count * 2   
                    break
            '''
            '''
            if (len(sector.quads) == quad_count_begin):
                sector.walls_begin = -1 # no interior walls here
            else:
                sector.walls_begin = quad_count_begin # original start
            '''
            
    def create_quad(self, p1, p2, p3, p4, index=-1):
        ''' Quad making helper '''
        quad = Quad()
        quad.vertices[0] = p1
        quad.vertices[1] = p2
        quad.vertices[2] = p3
        quad.vertices[3] = p4  
        quad.ldef_index = index # link back to linedef that created this quad
        return quad

    def is_vert_localized(self, sector, vertex):
        vert_index = -1
        for i in range(len(sector.local_verts)):
            if sector.local_verts[i].x == vertex.x and sector.local_verts[i].y == vertex.y and sector.local_verts[i].z == vertex.z:
                vert_index = i
                break
        return vert_index

    def get_connecting_line(self, sector, line_start):
        linedefs = self.doomwad.get_sector_linedefs(sector.index)
        connecting_line = None 
        for ldef in linedefs:
            if ldef.back_sidedef_ref != None:
                continue # skip 
            if ldef.vertex_start == line_start.vertex_end:
                connecting_line = ldef 
                break
        return connecting_line

    def sector_sort_check(self, sector):
        linedefs = self.doomwad.get_sector_linedefs(sector.index)
        ccw_ldef_count = 0
        
        for index in range(len(linedefs)):
            ldef_1 = linedefs[index]
            
            # skip two-sided linedefs
            if ldef_1.back_sidedef_ref != None:
                continue 

            # we have a valid line, get connecting line
            ldef_2 = self.get_connecting_line(sector, ldef_1)

            if ldef_2 == None:
                # skip this dead end
                continue

            # check winding order 
            vx = self.doomwad.vertices[ldef_1.vertex_end].x - self.doomwad.vertices[ldef_1.vertex_start].x
            vy = self.doomwad.vertices[ldef_1.vertex_end].y - self.doomwad.vertices[ldef_1.vertex_start].y
            a = np.array([vx, vy, 0])  

            vx = self.doomwad.vertices[ldef_2.vertex_end].x - self.doomwad.vertices[ldef_2.vertex_start].x
            vy = self.doomwad.vertices[ldef_2.vertex_end].y - self.doomwad.vertices[ldef_2.vertex_start].y
            b = np.array([vx, vy, 0]) 

            crossp = np.cross(a, b)
            
            if crossp[2] < 0:
                # cw 
                pass
            else:
                # ccw
                ccw_ldef_count = ccw_ldef_count + 1
     
        if ccw_ldef_count > 0:
            return True
        
        return False

    def localize_sector(self, sector):
        #print("\tLocalize sector..")
        sector.local_linedefs = []
        sector.local_verts = []
        
        sector.local_linedefs = copy.deepcopy(self.doomwad.get_sector_linedefs(sector.index))
        
        for other_sector in self.doomwad.sectors:
            if other_sector.index == sector.index:
                continue
            
            other_linedefs = self.doomwad.get_sector_linedefs(other_sector.index)

            # check if any other sectors have twosided linedefs that point back to this sector
            # if so, concat the list in sector linedefs
            for ldef in other_linedefs:
                if ldef.twosided:
                    #print("found 2sided in sector", other_sector.index)
                    if ldef.back_sidedef_ref != None:
                        if ldef.back_sidedef_ref.sector_index == sector.index:
                            # add it
                            #print("sector points to", ldef.back_sidedef_ref.sector_index)
                            sector.local_linedefs.append(copy.deepcopy(ldef))
        
        for quad in sector.quads:
            for i in range(4):
                vert = self.vertices3[ quad.vertices[i] ]
                vert_index = self.is_vert_localized(sector, vert)
                if vert_index < 0:
                    # add new vert 
                    sector.local_verts.append(copy.deepcopy(vert))
                    vert_index = len(sector.local_verts) - 1
                quad.vertices[i] = vert_index

    def tint_check(self, sector, tex):
        if tex in self.jdata['texture_tints']:
            # check if this sector is already flagged for tint
            if not (sector.flags & self.SEC_FLAG_TINT):
                # set flag
                sector.flags |= self.SEC_FLAG_TINT
                # set tint type
                sector.tint = self.convert_tint_color(self.jdata['texture_tints'].get(tex))

    def build_flats(self):
        print("Building flats")

        for sector in self.doomwad.sectors:
            ceiling_flats = []
            floor_flats = []      
            sloped_floor = True if sector.special == 102 else False 

            if sector.aabb.area_height <= self.MAX_ORTH_SEG_SIZE:
                rows = 1
                step_y = sector.aabb.area_height
            else:
                rows = int(math.ceil(sector.aabb.area_height / self.MAX_ORTH_SEG_SIZE))
                step_y = self.MAX_ORTH_SEG_SIZE

            if sector.aabb.area_width <= self.MAX_ORTH_SEG_SIZE:
                cols = 1
                step_x = sector.aabb.area_width
            else:
                cols = int(math.ceil(sector.aabb.area_width / self.MAX_ORTH_SEG_SIZE)) 
                step_x = self.MAX_ORTH_SEG_SIZE

            linedefs = self.doomwad.get_all_sector_linedefs(sector.index)  

            # build floors in CCW winding order so that normals point upward

            start = Vertex2(sector.aabb.rect.x1, sector.aabb.rect.y1)                

            for row in range(rows):      
                # check if floor area is unaligned
                if rows > 1:
                    if start.y % self.MAX_ORTH_SEG_SIZE != 0:
                        step_y = start.y % self.MAX_ORTH_SEG_SIZE
                
                    # check if floor row is leaving sector y bounds
                    if start.y - step_y < sector.aabb.rect.y2:
                        # yes, clamp it
                        step_y = start.y - sector.aabb.rect.y2                                

                for col in range(cols):     
                    if cols > 1:
                        # check if floor area is unaligned
                        if start.x % self.MAX_ORTH_SEG_SIZE != 0:
                            step_x = step_x - (start.x % self.MAX_ORTH_SEG_SIZE)

                        # check if floor column is leaving sector x bounds
                        if start.x + step_x > sector.aabb.rect.x2:
                            # yes, clamp it
                            step_x = sector.aabb.rect.x2 - start.x                                                             

                    # build floor flats in CCW winding order
                    
                    p1 = Vertex3(start.x, sector.floor_height, start.y - step_y) 
                    p2 = Vertex3(start.x + step_x, sector.floor_height, start.y - step_y) 
                    p3 = Vertex3(start.x + step_x, sector.floor_height, start.y)       
                    p4 = Vertex3(start.x, sector.floor_height, start.y)              
                    
                    '''
                        p4 ------------ p3
                        |               |
                        |               |
                        |               |
                        p1 ------------ p2
                    '''

                    ceiling_height = 0
                    slope_direction = ''
                    ny = 0

                    if sloped_floor:
                        # the slope is either running up or down
                        for ldef in linedefs:
                            if ldef.back_sidedef_ref is not None and sector.index != ldef.back_sidedef_ref.sector_index:
                                line_start = self.doomwad.vertices[ldef.vertex_start]
                                line_end = self.doomwad.vertices[ldef.vertex_end] 
                                
                                # get line vector
                                vx = line_end.x - line_start.x 
                                vy = line_end.y - line_start.y
                                nx = vy
                                ny = -vx if vx != 0 else 0

                                # update floor height on one side 
                                if nx == 0: # slope is running vertically in map 
                                    slope_direction = 'v'
                                    if ny < 0:                                        
                                        p3.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height
                                        p4.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height    
                                        ceiling_height = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].ceiling_height                                             
                                    else:
                                        p1.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height
                                        p2.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height 
                                        ceiling_height = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].ceiling_height 
                                else: # slope is running horizontally
                                    slope_direction = 'h'    
                                    if nx > 0:
                                        p1.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height
                                        p4.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height    
                                        ceiling_height = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].ceiling_height       
                                    else:
                                        p2.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height
                                        p3.y = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].floor_height    
                                        ceiling_height = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index].ceiling_height                                                       
                    else:
                        ceiling_height = sector.ceiling_height 

                    p1 = self.vertex3_to_index(p1)
                    p2 = self.vertex3_to_index(p2)
                    p3 = self.vertex3_to_index(p3)
                    p4 = self.vertex3_to_index(p4)

                    quad = self.create_quad(p1, p2, p3, p4)   
                    quad.ceiling_height = ceiling_height 

                    if sloped_floor:
                        quad.is_sloped = True 
                        quad.slope_direction = slope_direction
                        quad.nx = nx
                        quad.ny = ny
                    else:
                        quad.is_sloped = False 
                        quad.slope_direction = ''
                        quad.nx = 0
                        quad.ny = 0

                    # quad.is_elevator = False
                    quad.texture = sector.floor_tex          

                    # if this texture is tinted, flag sector appropriately
                    self.tint_check(sector, quad.texture)                    

                    start.x += step_x # advance x step                                

                    # test quad points for sector membership
                    if rows > 1 and cols > 1:
                    #if step_x >= self.MAX_ORTH_SEG_SIZE and step_y >= self.MAX_ORTH_SEG_SIZE:
                        if self.quad_within_linedefs(quad, linedefs):
                            
                            # check if floor quad belongs to current sector
                            # this check is needed when sectors have inner sectors
                            # or what if I limit this in level design?

                            """
                            # check if there is already a quad in this x/y space
                            # this check spawns across sectors since they can be nested
                            while True:
                                result = self.get_quad_at(  self.vertices3[quad.vertices[0]].x,\
                                                            self.vertices3[quad.vertices[0]].z,\
                                                            self.vertices3[quad.vertices[2]].x,\
                                                            self.vertices3[quad.vertices[2]].z, 0, 2)
                            
                                if result['quad_index'] > -1:
                                    # we have overlap. remove prior      
                                    sector_index = result['sector_index']
                                    quad_index = result['quad_index']         
                                    del self.doomwad.sectors[sector_index].quads[quad_index]   
                                    #print("delete")
                                else:
                                    break
                            """
                            floor_flats.append(quad)
                        # else: 
                        #    print("outside!")
                    else:      
                        floor_flats.append(quad)

                    if cols > 1: # reset
                        step_x = self.MAX_ORTH_SEG_SIZE
                    
                start.x = sector.aabb.rect.x1
                start.y -= step_y

                if rows > 1: # reset
                    step_y = self.MAX_ORTH_SEG_SIZE
            
            # now check for elevators
            '''
            elevator_flats = []
            if sector.has_elevator:
                for floor in floor_flats:
                    p1 = Vertex3(self.vertices3[floor.vertices[0]].x, sector.floor_height+0.5, self.vertices3[floor.vertices[0]].z) 
                    p2 = Vertex3(self.vertices3[floor.vertices[1]].x, sector.floor_height+0.5, self.vertices3[floor.vertices[1]].z) 
                    p3 = Vertex3(self.vertices3[floor.vertices[2]].x, sector.floor_height+0.5, self.vertices3[floor.vertices[2]].z)       
                    p4 = Vertex3(self.vertices3[floor.vertices[3]].x, sector.floor_height+0.5, self.vertices3[floor.vertices[3]].z)     
                    
                    p1 = self.vertex3_to_index(p1)
                    p2 = self.vertex3_to_index(p2)
                    p3 = self.vertex3_to_index(p3)
                    p4 = self.vertex3_to_index(p4)

                    quad = self.create_quad(p1, p2, p3, p4)   
                    quad.texture = "T028"
                    quad.is_elevator = True
                    elevator_flats.append(quad)

            if len(elevator_flats) > 0:
                floor_flats.extend(elevator_flats)
            '''

            sector.floor_count = len(floor_flats)

            if len(floor_flats) > 0:
                sector.quads.extend(floor_flats)

            # now build ceiling as long as we have a ceiling
            # ceiling flats will be mirrors of floor flats
            # differences will include texture and CW winding order

            if sector.ceiling_tex != None:
                ceiling_flats = []

                for floor in floor_flats:         
                    # make sure we skip elevator floors
                    '''
                    if floor.is_elevator:
                        print("skip ceiling elevator")
                        continue 
                    '''                    

                    quad = copy.deepcopy(floor)
                    temp = quad.vertices[0]
                    quad.vertices[0] = quad.vertices[1]
                    quad.vertices[1] = temp
                    temp = quad.vertices[3]
                    quad.vertices[3] = quad.vertices[2] 
                    quad.vertices[2] = temp
                    quad.texture = sector.ceiling_tex

                    self.tint_check(sector, quad.texture) 

                    '''
                        p3 ------------ p4
                        |               |
                        |               |
                        |               |
                        p2 ------------ p1
                    '''

                    # raise height
                    verts = []
                    for i in range(4):
                        vert = Vertex3(self.vertices3[quad.vertices[i]].x, sector.ceiling_height, self.vertices3[quad.vertices[i]].z)      
                        verts.append(vert)                  
 
                    if quad.is_sloped:
                        # adjust ceiling height 
                        if quad.slope_direction == 'v':
                            # slope runs vertically
                            if quad.ny > 0:
                                verts[0].y = quad.ceiling_height 
                                verts[1].y = quad.ceiling_height
                            else:
                                verts[2].y = quad.ceiling_height 
                                verts[3].y = quad.ceiling_height
                        else: # slope runs horizontally
                            if quad.nx > 0:
                                verts[1].y = quad.ceiling_height 
                                verts[2].y = quad.ceiling_height
                            else:
                                verts[0].y = quad.ceiling_height 
                                verts[3].y = quad.ceiling_height

                    for i in range(4):
                        vert = self.vertex3_to_index(verts[i])
                        quad.vertices[i] = vert
                    
                    ceiling_flats.append(quad)                               

                sector.ceiling_count = len(ceiling_flats)

                if len(ceiling_flats) > 0:
                    sector.quads.extend(ceiling_flats)      

            sector.last_flat_quad_index = len(sector.quads) - 1
                               
    # this will return the first hit
    def get_quad_at(self, start_x, start_y, end_x, end_y, ia, ib):
        ret = {
            'sector_index': None,
            'quad_index': -1,
            'quad': None
        } 
        
        for sector in self.doomwad.sectors:
            if ret['quad_index'] > -1:
                break 
            for index, quad in enumerate(sector.quads):
                if self.vertices3[quad.vertices[ia]].x == start_x and self.vertices3[quad.vertices[ia]].z == start_y:
                    if self.vertices3[quad.vertices[ib]].x == end_x and self.vertices3[quad.vertices[ib]].z == end_y:
                        ret['sector_index'] = sector.index
                        ret['quad'] = quad 
                        ret['quad_index'] = index
                        break
        
        return ret

    def swap_verts(self, quad, v1, v2):
        temp_x = quad.vertices[v1].x
        temp_y = quad.vertices[v1].y
        temp_z = quad.vertices[v1].z
        quad.vertices[v1].x = quad.vertices[v2].x
        quad.vertices[v1].y = quad.vertices[v2].y
        quad.vertices[v1].z = quad.vertices[v2].z
        quad.vertices[v2].x = temp_x
        quad.vertices[v2].y = temp_y
        quad.vertices[v2].z = temp_z

    """
    def is_point_within_linedefs(self, linedefs, xp, yp, debug=False):
        ret = False
        count = 0

        if debug:
            print("checking point", xp, yp)

        for ldef in linedefs:        
            line_start = self.doomwad.vertices[ldef.vertex_start]
            line_end = self.doomwad.vertices[ldef.vertex_end]     

            if debug:
                print("checking line", line_start.x, line_start.y, "=>", line_end.x, line_end.y)                          

            # check if point is within the edges y extents 
            if yp > line_start.y and yp > line_end.y:                    
                continue 

            if yp < line_start.y and yp < line_end.y:                   
                continue            

            # is edge a vertical line?
            if line_start.x == line_end.x:                           
                # yes, is point within y bounds?
                if yp >= line_start.y and yp <= line_end.y or \
                    yp >= line_end.y and yp <= line_start.y:
                    # yes
                    if xp >= line_start.x:
                        count = count + 1                                                                                                                 
                continue

            # is edge a horizontal line?
            if line_start.y == line_end.y:    
                # yes, skip                 
                continue

            # y = mx + c           

            # calc slope
            delta_x = line_end.x - line_start.x
            delta_y = line_end.y - line_start.y
        
            m = delta_y / delta_x 

            # calc y intercept
            c = line_start.y - (m * line_start.x)

            x0 = (yp - c) / m              

            if line_end.y > line_start.y:
                if xp >= x0:
                    count = count + 1                                                                              
            else:
                if xp > x0:
                    count = count + 1                                                                                                

        if count % 2 == 1:
            ret = True 

        return ret
    """

    def is_point_within_aabb(self, xp, yp, aabb):
        ret = 0

        if xp > aabb.rect.x1 and xp < aabb.rect.x2:
            if yp < aabb.rect.y1 and yp > aabb.rect.y2: # y-axis is inverted
                ret = 1

        return ret

    def quad_within_linedefs(self, quad, ldefs, debug=False):
        ret = False

        points = [Vertex2() for i in range(4)]

        points[0].x = self.vertices3[ quad.vertices[0] ].x + 2
        points[0].y = self.vertices3[ quad.vertices[0] ].z - 1
        points[1].x = self.vertices3[ quad.vertices[1] ].x + 2
        points[1].y = self.vertices3[ quad.vertices[1] ].z + 1
        points[2].x = self.vertices3[ quad.vertices[2] ].x - 2
        points[2].y = self.vertices3[ quad.vertices[2] ].z + 1
        points[3].x = self.vertices3[ quad.vertices[3] ].x - 2
        points[3].y = self.vertices3[ quad.vertices[3] ].z - 1

        for i in range(len(points)):
            count = 0
            point = points[i]

            for ldef in ldefs:        
                line_start = self.doomwad.vertices[ldef.vertex_start]
                line_end = self.doomwad.vertices[ldef.vertex_end]                   

                if debug:
                    print("line", line_start.x, line_start.y, "=>", line_end.x, line_end.y)

                # check if point is within the edges y extents 
                if point.y > line_start.y and point.y > line_end.y:    
                    if debug:
                        print("out of y extents")
                    continue 

                if point.y < line_start.y and point.y < line_end.y:    
                    if debug:
                        print("out of y extents") 
                    continue            

                # is edge a vertical line?
                if line_start.x == line_end.x:                           
                    # yes 
                    # is point within y bounds?
                    if point.y >= line_start.y and point.y <= line_end.y or \
                        point.y >= line_end.y and point.y <= line_start.y:
                        # yes
                        if point.x >= line_start.x:
                            count = count + 1       
                            if debug:
                                print("inside vertical line")   
                        else:
                            if debug:
                                print("not past vertical line x")  
                    else:
                        if debug:
                            print("outside vertical line extents")                                                  
                    continue

                # is edge a horizontal line?
                if line_start.y == line_end.y:      
                    if debug:
                        print("ignoring horizontal line")
                    continue

                # y = mx + c           

                # calc slope
                delta_x = line_end.x - line_start.x
                delta_y = line_end.y - line_start.y
            
                m = delta_y / delta_x 

                # calc y intercept
                c = line_start.y - (m * line_start.x)

                x0 = (point.y - c) / m              

                if line_end.y > line_start.y:
                    if point.x >= x0:
                        count = count + 1     
                        if debug:
                            print("inside sloped line")         
                    else:
                        if debug:
                            print("outside sloped line")                                         
                else:
                    if point.x > x0:
                        count = count + 1   
                        if debug:
                            print("inside sloped line")   
                    else:
                        if debug:
                            print("outside sloped line")                                                               

            if count % 2 == 1:
                ret = True 
                break
        
        return ret

    def process_sectors(self):
        # process sectors

        for sector in self.doomwad.sectors:
            #sector.flags = 0
            sector.floor_count = 0
            sector.ceiling_count = 0
            sector.tint = 0
            # sector.has_elevator = True if sector.special == 103 else False

            #sector.aabb = self.calc_sector_aabb(sector)     
            #sector.world_center = Vertex2((sector.aabb.x1+sector.aabb.x2)/2, (sector.aabb.y1+sector.aabb.y2)/2)

            # adjust ceiling height, editor doesn't go low enough
            if sector.special == self.DOOR_TYPE_SIMPLE:
                if sector.ceiling_height - sector.floor_height <= 0.0625:
                    sector.ceiling_height = sector.floor_height + 0.015625
                
            linedefs = self.doomwad.get_sector_linedefs(sector.index)  

            for ldef in linedefs:
                ldef.flags = 0

                # solid two-sided linedef hack
                if ldef.tag == 999 and ldef.twosided == True:
                    ldef.flags = ldef.flags | 0x20000 # bit 17 (impassable)
                    ldef.tag = 0

                if ldef.tag > 0:
                    ldef.flags = ldef.flags | ldef.tag << 4
                
                # check for twosided linedefs that are separated by elevation
                if ldef.twosided == True:
                    ldef.flags = ldef.flags | 0x10000 # bit 16 (two sided)

                    # make impassable if this line has middle textures
                    if (ldef.back_sidedef_ref is not None and ldef.back_sidedef_ref.middle_texture is not None) or (ldef.front_sidedef_ref is not None and ldef.front_sidedef_ref.middle_texture is not None):
                        # if this texture is not defined in the config 'passable_middles', make it impassable
                        make_impassable = True # default

                        if ldef.back_sidedef_ref is not None:
                            if ldef.back_sidedef_ref.middle_texture in self.jdata["passable_middles"]:
                                make_impassable = False

                        if ldef.front_sidedef_ref is not None:
                            if ldef.front_sidedef_ref.middle_texture in self.jdata["passable_middles"]:
                                make_impassable = False

                        if make_impassable:
                            ldef.flags = ldef.flags | 0x20000 # bit 17 (impassable)

                    # make impassable if door
                    if sector.special == self.DOOR_TYPE_SIMPLE:
                        ldef.flags = ldef.flags | 0x20000 # bit 17 (impassable)
                        ldef.flags = ldef.flags | 0x40000 # bit 18 (door linedef)                        

                    '''
                    start = self.doomwad.get_vertex(ldef.vertex_start)
                    end = self.doomwad.get_vertex(ldef.vertex_end)
                    sector_back = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index]
                    sector_front = self.doomwad.sectors[ldef.front_sidedef_ref.sector_index]
                    if abs(sector_back.floor_height - sector_front.floor_height) >= 1:                        
                        ldef.flags = ldef.flags | 0x20000 # bit 17 (impassable)
                    '''
                else:
                    ldef.flags = ldef.flags | 0x20000 # bit 17 (impassable)

                if ldef.back_sidedef_ref != None:
                    # sector has a neighbor
                    neighbor_sector = self.doomwad.sectors[ldef.back_sidedef_ref.sector_index]                          
                    #print(sector.index,"has neighbor",ldef.back_sidedef_ref.sector_index)
                    # if sector is inside its neighbor then add it as a child       
                    #print("sector",sector.index," has back sector", ldef.back_sidedef_ref.sector_index)                 
                    
                    
                    if self.is_point_within_aabb(sector.world_center.x, sector.world_center.y, neighbor_sector.aabb) > 0:
                        sector.flags &= ~self.SEC_FLAG_PARENT
                        if sector.index not in neighbor_sector.child_sectors: # add it?
                            neighbor_sector.child_sectors.append(sector.index)       
                    
                    '''
                    if self.is_point_within_aabb(neighbor_sector.world_center.x, neighbor_sector.world_center.y, sector.aabb) > 0:
                        neighbor_sector.flags &= ~self.SEC_FLAG_PARENT # is a child
                        if neighbor_sector.index not in sector.child_sectors: # add it?
                            sector.child_sectors.append(neighbor_sector.index)                              
                    '''
                # check for journal
                if ldef.special == 6000:
                    self.journals.append(ldef.tag) # tag = key              
                           
            # partition lines
            sector.parted_linedefs = []
            #debug = True if sector.index == 14 else False
            debug = False
            for ldef in linedefs:
                parts = self.partition_linedef(ldef, debug)
                sector.parted_linedefs.extend(parts)
            
            # set sorted flag
            if self.sector_has_inner_walls(sector):
                sector.flags |= self.SEC_FLAG_REND_SORTED
            '''
            else:
                # does sector have more than 1 protruded child?
                if sector.flags & self.SEC_FLAG_REND_PROTRUDE and len(sector.child_sectors) > 1:
                    sector.flags |= self.SEC_FLAG_REND_SORTED
            '''

    def calc_sector_aabb(self, sector):
        aabb = AABB()

        aabb.rect.x1 = 1000000
        aabb.rect.y1 = -1000000
        aabb.rect.x2 = -1000000
        aabb.rect.y2 = 1000000

        linedefs = self.doomwad.get_all_sector_linedefs(sector.index)  

        for ldef in linedefs:            
            start = self.doomwad.vertices[ldef.vertex_start]
            end = self.doomwad.vertices[ldef.vertex_end]               

            # find top left
            if start.x < aabb.rect.x1:
                aabb.rect.x1 = start.x

            if start.y > aabb.rect.y1:
                aabb.rect.y1 = start.y

            if end.x < aabb.rect.x1:
                aabb.rect.x1 = end.x

            if end.y > aabb.rect.y1:
                aabb.rect.y1 = end.y

            # find bottom right

            if start.x > aabb.rect.x2:
                aabb.rect.x2 = start.x

            if start.y < aabb.rect.y2:
                aabb.rect.y2 = start.y

            if end.x > aabb.rect.x2:
                aabb.rect.x2 = end.x

            if end.y < aabb.rect.y2:
                aabb.rect.y2 = end.y       

        aabb.area_width = abs(aabb.rect.x2 - aabb.rect.x1)
        aabb.area_height = abs(aabb.rect.y2 - aabb.rect.y1)

        return aabb

    def create_ldef_from_part(self, part):
        vertex_start = self.doomwad.vertex_to_index(part.begin.x, part.begin.y)
        if vertex_start < 0:
            vertex_start = self.doomwad.add_vertex(part.begin.x, part.begin.y) 

        vertex_end = self.doomwad.vertex_to_index(part.end.x, part.end.y)
        if vertex_end < 0:
            vertex_end = self.doomwad.add_vertex(part.end.x, part.end.y)

        ldef = copy.deepcopy(part.ldef_ref)
        ldef.vertex_start = vertex_start 
        ldef.vertex_end = vertex_end 
        return ldef
    
    """
    def set_render_flags(self, sector):
        # if sector is a portal sector then figure out the render style needed
        sector.flags |= self.SEC_FLAG_REND_FLAT # assume
        if sector.flags & self.SEC_FLAG_OUTER:
            for child_index in sector.child_sectors:
                # stop once we find a render style match
                # level designer needs to take care to not mix styles
                child_sector = self.doomwad.sectors[child_index]
                if child_sector.floor_height < sector.floor_height or child_sector.ceiling_height > sector.ceiling_height:
                    sector.flags &= ~self.SEC_FLAG_REND_FLAT
                    sector.flags |= self.SEC_FLAG_REND_INVERT                    
                    break
                if child_sector.ceiling_height < sector.ceiling_height or child_sector.floor_height > sector.floor_height:
                    sector.flags &= ~self.SEC_FLAG_REND_FLAT
                    sector.flags |= self.SEC_FLAG_REND_PROTRUDE 
                    break           
    """                

    def partition_linedef(self, ldef, debug=False):
        parts = []
        parted_ldefs = [] 

        begin = copy.deepcopy(self.doomwad.vertices[ldef.vertex_start])
        end = copy.deepcopy(self.doomwad.vertices[ldef.vertex_end])

        # partition both single sided and twosided linedefs

        # line vector
        v = Vertex2(end.x - begin.x, end.y - begin.y)
        magnitude = round( math.sqrt(v.x * v.x + v.y * v.y) )
        
        if (magnitude == 0):
            print("zero mag", magnitude)
            print("begin",begin.x*16,begin.y*16)
            print("end",end.x*16, end.y*16)

        # line vector normalized
        vn = Vertex2(v.x / magnitude, v.y / magnitude)

        # segments will be 2.82 units max when line is 45*
        # segments will be 4 units max when line is orthagonal 
        if vn.x == 0 or vn.y == 0: # orthagonal
            if debug:
                print("orth line")
            max_seg_scale = self.MAX_ORTH_SEG_SIZE
        else: # 45*
            max_seg_scale = self.MAX_DIAG_SEG_SIZE
            if debug:
                print("diag line")

        if magnitude >= max_seg_scale:
            part_scale = max_seg_scale
        else:
            part_scale = magnitude

        part_begin = Vertex2(begin.x, begin.y)
        part_end = Vertex2()
        parts_magnitude = 0

        if debug == True:
            print("part ldefs begin ------------------------------------")
            print("begin / end", begin.x*16, begin.y*16, end.x*16, end.y*16)
            print("magnitude", magnitude)
            print("vector normal", v.x, v.y)
            print("max seg scale", max_seg_scale)
            print("part scale", part_scale)

        if part_scale == magnitude:
            # single segment
            part_end.x = end.x
            part_end.y = end.y
            parts.append(Linedef_Part(copy.deepcopy(part_begin), copy.deepcopy(part_end), ldef))
            if debug:
                print("\t",part_begin.x*16, part_begin.y*16," => ", part_end.x*16, part_end.y*16)
        else:
            # multiple segments
            while True:
                part_end.x = round(part_begin.x + part_scale * vn.x)
                part_end.y = round(part_begin.y + part_scale * vn.y)

                parts_magnitude += round( math.sqrt((part_end.x-part_begin.x)*(part_end.x-part_begin.x) + (part_end.y-part_begin.y)*(part_end.y-part_begin.y)) )
                
                if parts_magnitude >= magnitude:
                    # clamp it here 
                    part_end.x = end.x 
                    part_end.y = end.y
                    parts.append(Linedef_Part(copy.deepcopy(part_begin), copy.deepcopy(part_end), ldef))
                    if debug:
                        print("\t",part_begin.x*16, part_begin.y*16," => ", part_end.x*16, part_end.y*16)
                    break

                # still going
                parts.append(Linedef_Part(copy.deepcopy(part_begin), copy.deepcopy(part_end), ldef))

                if debug:
                    print("\t",part_begin.x*16, part_begin.y*16," => ", part_end.x*16, part_end.y*16)

                part_begin.x = part_end.x
                part_begin.y = part_end.y

        # convert parted linedefs into proper linedef format and update vertex table
        for part in parts:
            parted_ldefs.append(self.create_ldef_from_part(part))

        return parted_ldefs

    # def write_int(self, fout, value, s=True):
    #    ''' Write value as 1 byte integer '''
    #    fout.write( int(value).to_bytes(1, byteorder='big', signed=s) )

    def write_int4(self, fout, value, si=True):
        ''' Write value as 4 byte integer '''
        fout.write( int(value).to_bytes(4, byteorder='big', signed=si) )   

    # def write_ascii(self, fout, chr):
    #    ''' Write value as single byte character '''
    #    fout.write( ord(chr).to_bytes(1, byteorder='big', signed=True) )

    def to_fixed_16(self, value):
        ''' Convert value from base 10 to fixed point 16:16 '''
        return value * self.ONE_F16

    def convert_tint_color(self, tint_name):
        if tint_name == "red":
            return 0
        if tint_name == "green":
            return 1
        if tint_name == "blue":
            return 2
        else:
            print("Error. Invalid tint type", tint_name)
            return -1

    def convert_light_level(self, light_level):
        match light_level:
            case 0:
                return -3   # darkest
            case 50:
                return -2   # darker
            case 100:
                return -1   # dark
            case 192:
                return 0    #normal
            case 200:
                return 1    #bright
        return 0 # not found, default

    # return 0 for anything to ignore on the engine side
    # some of this stuff is only important during wad conversion
    def convert_sector_action_type(self, action_type):
        match action_type:
            case 0:
                return 0
            case self.DOOR_TYPE_SIMPLE:
                return 1
            case 100:       # strobe light
                return 2           
            case 5:         # acid damage 5
                return 3       
            case 6:
                return 4     
            case 101:       # sloped vertical hallway walls with riser
                return 7
            case 102:
                return 9    # sloped floors
            case 103:       # elevator sector
                return 5
            case 104:       # teleportation pit
                return 6
            case 105:       # sloped vertical wall sector without riser
                return 8
            case 321:
                return 10    # endgame logic hook
        return 0

    def convert_ldef_action_type(self, action_type):
        match action_type:
            case DoomWad.ACTION_TELEPORT_WR: # doom-like teleport
                return 1
            case 2000:      # skybox
                return 2           
            case DoomWad.ACTION_TELEPORT_W1: # linear teleport
                return 3
            case 4000:      # strobe
                return 4
            case 9000:      # drop sectors
                return 5 
            case DoomWad.ACTION_TELEPORT_W1_MO: # trans teleport
                return 6
            case DoomWad.ACTION_TELEPORT_WR_MO: # map-switch
                return 7
            case DoomWad.ACTION_W1_LIFT_LOWER_WAIT_RAISE: # trigger raise sectors
                return 8      
            case 5000:      # unlock door switch
                return 9 
            case 6000:      # journal
                return 10 
            case 6001:      # open locked door temporarily switch
                return 11
            case 9100:      # trap trigger
                return 12
            case 555:
                return 13   # trigger end-game
            case 103:       # doom-like elevator
                return 14            
            case 6002:      # endless hallway
                return 15
            # case 700:
            #    return 700    
        return 0 # not found

    def convert_thing_type(self, thing_type):
        # player thing position is no longer tied to map files 
        # this is because the engine isn't like doom and maps 
        # are loaded seamlessly. player data is global.
        assert thing_type != DoomWad.THING_PLAYER_1

        match thing_type:
            case DoomWad.THING_PLAYER_1:
                return 0
            case DoomWad.THING_MEDKIT:
                return 1
            case DoomWad.THING_TELEPORT_D:
                return 2
            case DoomWad.THING_IMP:
                return 7
            case DoomWad.THING_FORMER_HUMAN:
                return 23
            case DoomWad.THING_LSOUL:
                return 5
            case DoomWad.THING_SHOTGUN:
                return 8
            case DoomWad.THING_MACHINEGUN:
                return 9
            case DoomWad.THING_CHAINSAW: # pistol
                return 10
            case DoomWad.THING_DEMON:
                return 11
            case DoomWad.GREEN_ARMOR:
                return 13
            case DoomWad.CELL_CHARGE:
                return 14
            case DoomWad.THING_RED_KEY:
                return 15
            case DoomWad.THING_BFG:
                return 19
            case DoomWad.THING_BLUE_KEY:
                return 16
            case DoomWad.THING_YELLOW_KEY:
                return 17
            case DoomWad.THING_RED_SKULL_KEY: # purple key
                return 18
            case DoomWad.THING_PLASMA:
                return 21
            case DoomWad.THING_BLUE_ARMOR:
                return 22
            case DoomWad.THING_AMMO_CLIP:
                return 24
            case DoomWad.THING_SPECTRE:
                return 25
            case DoomWad.THING_BARON:
                return 26
            case DoomWad.THING_CANDLE:
                return 27
            case DoomWad.THING_CACODEMON:
                return 28
            case DoomWad.THING_CANDELABRA:
                return 29
            case DoomWad.THING_IMPALED_HUMAN:
                return 30
            case DoomWad.THING_DEAD_PLAYER:
                return 31
        return -1 # not found
    
    def convert_thing_angle(self, angle):
        match angle:
            case 0:
                return 0
            case 45:
                return 32
            case 90:
                return 64
            case 135:
                return 96
            case 180:
                return 128
            case 225:
                return 160
            case 270:
                return 192
            case 315:
                return 224
        return 0 # catch all            

    def export_begin_section(self, heading, fout):
        print(heading)
        size_pos = fout.tell()
        self.write_int4(fout, 0)
        data_start = fout.tell()
        return size_pos, data_start


    def export_end_section(self, fout, size_pos, data_start):
        data_end = fout.tell()
        data_size = data_end - data_start
        fout.seek(size_pos)
        self.write_int4(fout, data_size)
        fout.seek(data_end)
        print("\tsection bytes written", data_size)
        return data_size

    def export(self, save_to):
        errors = False 
        bounds_x1 = 999999999 # left most
        bounds_y1 = -999999999 # top most
        bounds_x2 = -999999999 # right most
        bounds_y2 = 999999999 # bottom most

        with open(save_to, "wb") as fout:

            # write blockmap ------------------------------------------
            size_pos, data_start = self.export_begin_section("BLOCKMAP", fout)

            self.write_int4(fout, self.to_fixed_16(self.doomwad.blockmap.x_origin))
            self.write_int4(fout, self.to_fixed_16(self.doomwad.blockmap.y_origin))
            self.write_int4(fout, self.doomwad.blockmap.width)
            self.write_int4(fout, self.doomwad.blockmap.height)

            print(f"\tblockmap size {self.doomwad.blockmap.width}x{self.doomwad.blockmap.height}")

            bm_count = 0
            for block in self.doomwad.blockmap.blocks:
                self.write_int4(fout, len(block.linedef_links))
                for link in block.linedef_links:
                    self.write_int4(fout, link)
                    bm_count = bm_count + 1
            print("\tbm_count", bm_count)

            assert self.export_end_section(fout, size_pos, data_start) < self.MAX_SCRATCH_BUFFER_BYTES

            # write map linedefs ----------------------------------------
            size_pos, data_start = self.export_begin_section("LINEDEFS", fout)

            print(f"\t{len(self.doomwad.linedefs)} linedefs")
            self.write_int4(fout, len(self.doomwad.linedefs))

            for ldef in self.doomwad.linedefs:
                start = self.doomwad.vertices[ldef.vertex_start]
                end = self.doomwad.vertices[ldef.vertex_end]
                special = self.convert_ldef_action_type(ldef.special)
                ldef.flags = ldef.flags | special # bits 0 - 3
                self.write_int4(fout, self.to_fixed_16(start.x))
                self.write_int4(fout, self.to_fixed_16(start.y))
                self.write_int4(fout, self.to_fixed_16(end.x))
                self.write_int4(fout, self.to_fixed_16(end.y))
                self.write_int4(fout, ldef.flags)     

                if start.x < bounds_x1:
                    bounds_x1 = start.x 
                if end.x < bounds_x1:
                    bounds_x1 = end.x 
                
                if start.x > bounds_x2:
                    bounds_x2 = start.x 
                if end.x > bounds_x2:
                    bounds_x2 = end.x

                if start.y > bounds_y1:
                    bounds_y1 = start.y                
                if end.y > bounds_y1:
                    bounds_y1 = end.y

                if start.y < bounds_y2:
                    bounds_y2 = start.y                
                if end.y < bounds_y2:
                    bounds_y2 = end.y

                if ldef.twosided:
                    #self.write_int4(fout, 1)
                    self.write_int4(fout, ldef.front_sidedef_ref.sector_index)  # front
                    self.write_int4(fout, ldef.back_sidedef_ref.sector_index)   # back
                else:
                    #self.write_int4(fout, 0)
                    self.write_int4(fout, ldef.front_sidedef_ref.sector_index)
                    #self.write_int4(fout, -1)
                    self.write_int4(fout, -1)       

            assert self.export_end_section(fout, size_pos, data_start) < self.MAX_SCRATCH_BUFFER_BYTES

            # reject map ---------------------------------------------------
            size_pos, data_start = self.export_begin_section("REJECT TABLE", fout)
            print(f"\t{len(self.doomwad.reject_table)} entries")
            self.write_int4(fout, len(self.doomwad.reject_table))
            for reject_byte in self.doomwad.reject_table:                
                self.write_int4(fout, reject_byte)       
            assert self.export_end_section(fout, size_pos, data_start) < self.MAX_SCRATCH_BUFFER_BYTES

            # things --------------------------------------------------------
            size_pos, data_start = self.export_begin_section("THINGS", fout)
            print(f"\t{len(self.doomwad.things)} things")
            self.write_int4(fout, len(self.doomwad.things))
            for thing in self.doomwad.things:
                angle = self.to_fixed_16(self.convert_thing_angle(int(thing.angle)))
                self.write_int4(fout, self.to_fixed_16(thing.x))
                self.write_int4(fout, self.to_fixed_16(thing.y))
                self.write_int4(fout, self.convert_thing_type(thing.type))
                self.write_int4(fout, angle)
            assert self.export_end_section(fout, size_pos, data_start) < self.MAX_SCRATCH_BUFFER_BYTES

            # sectors -----------------------------------------------------
            size_pos, data_start = self.export_begin_section("SECTORS", fout)
            print(f"\t{len(self.doomwad.sectors)} sectors")
            self.write_int4(fout, len(self.doomwad.sectors))            
            for sector in self.doomwad.sectors:
                self.localize_sector(sector)                

                if sector.index in self.debug_sectors:                   
                    print("\t[Sector index ", sector.index,"]", sep="")
                    print("\tIs parent") if (sector.flags & self.SEC_FLAG_PARENT) else print("\tIs child")
                    print("\tLight level", sector.light_level,"->",self.convert_light_level(sector.light_level))
                    print("\tQuads",len(sector.quads))
                    print("\tFloor height",sector.floor_height)
                    print("\tCeiling height", sector.ceiling_height)
                    print("\tLinedefs", len(sector.local_linedefs))
                    print("\tFloor count", sector.floor_count)
                    print("\tCeiling count", sector.ceiling_count)
                    print("\tFlags", sector.flags)
                    print("\tTag", sector.tag_number)
                    print("\tSpecial", sector.special)                    
                    print("\tArea", sector.aabb.area_width, "x", sector.aabb.area_height)            

                if sector.index in self.debug_sectors:
                    if len(sector.child_sectors) > 0:
                        print("\tChild sectors", len(sector.child_sectors))
                        for child in sector.child_sectors:
                            print("\t\tChild", child)
              
                self.write_int4(fout, sector.tint)
                self.write_int4(fout, self.convert_light_level(sector.light_level))
                self.write_int4(fout, len(sector.quads))
                self.write_int4(fout, sector.last_flat_quad_index)
                self.write_int4(fout, self.to_fixed_16(sector.floor_height))
                self.write_int4(fout, self.to_fixed_16(sector.ceiling_height))
                self.write_int4(fout, len(sector.local_linedefs))
                self.write_int4(fout, sector.flags)
                self.write_int4(fout, sector.tag_number)
                converted_special = self.convert_sector_action_type(sector.special)                
                self.write_int4(fout, converted_special)                
                self.write_int4(fout, len(sector.child_sectors))

                for child in sector.child_sectors:
                    self.write_int4(fout, child)               

                # write vertices

                if sector.index in self.debug_sectors:
                    print("\tWriting", len(sector.local_verts),"vertices..")

                self.write_int4(fout, len(sector.local_verts))
                for vertex in sector.local_verts:
                    self.write_int4(fout, self.to_fixed_16(vertex.x))
                    self.write_int4(fout, self.to_fixed_16(vertex.y))
                    self.write_int4(fout, self.to_fixed_16(vertex.z))  

                # link linedefs 
                for ldef in sector.local_linedefs:
                    self.write_int4(fout, ldef.index)                    

                # geometry
                if sector.index in self.debug_sectors:
                    print("\tWriting", len(sector.quads), "quads..")
                
                # squeeze 2 indexes into a single word
                shift_table = [16, 0] # hold two vert luts per word
                for quad in sector.quads:
                    v = (quad.vertices[0] << 16) | quad.vertices[1]
                    #print(quad.vertices[0], quad.vertices[1],end=" ")
                    self.write_int4(fout, v, False)   

                    v = (quad.vertices[2] << 16) | quad.vertices[3]
                    #print(quad.vertices[2], quad.vertices[3])
                    self.write_int4(fout, v, False)

                    '''
                    quad_masks = 0
                    for k in range(4): # 4 verts per quad                    
                        if quad.vertices[k] > 255:
                            errors = True
                        quad_masks = quad_masks | (quad.vertices[k] << shift_table[k])    
                        print(quad.vertices[k], k)
                    self.write_int4(fout, quad_masks, False)                 
                    '''

                    if quad.texture is None:
                        tex_index = 0
                    else:
                        tex_index = self.get_texture_index(quad.texture)
                    
                        if tex_index == None:
                            print("Error! Quad missing texture. Sector", sector.index)                      

                    self.write_int4(fout, tex_index)
                    self.write_int4(fout, quad.ldef_index)        
                if sector.index in self.debug_sectors:                    
                    print()

            self.write_int4(fout, self.to_fixed_16(bounds_x1))  
            self.write_int4(fout, self.to_fixed_16(bounds_y1))  
            self.write_int4(fout, self.to_fixed_16(bounds_x2))  
            self.write_int4(fout, self.to_fixed_16(bounds_y2))  

            # write journals
            if sector.index in self.debug_sectors:
                print("\tWriting", len(self.journals),"journals..")
            self.write_int4(fout, len(self.journals))
            for j in self.journals:
                self.write_int4(fout, j)

            assert self.export_end_section(fout, size_pos, data_start) < self.MAX_SCRATCH_BUFFER_BYTES

        if errors:
            print("There are errors..")

###########################################################################################
# -------------------------------------- APP START -------------------------------------- #          
###########################################################################################

arg_parser = argparse.ArgumentParser()
arg_parser.add_argument('--file', dest='path', type=str, help='Path to WAD file')
arg_parser.add_argument('--out', dest='out', type=str, help='Path to Save export to')
# arg_parser.add_argument('--export', dest='export', action='store_true', help='Export data to 3DO')
args = arg_parser.parse_args()

if args.path == None:
    print('Missing WAD file path')
else:
    print("\nProcessing", args.path,"\n")
    doomwad = DoomWad(args.path)
        
    '''
    print(len(doomwad.nodes),"nodes found")

    print(len(doomwad.subsectors),"subsectors found")
    for ss in doomwad.subsectors:
        print(f"seg count {ss.seg_count}, first seg num {ss.first_seg_num}")
        seg_index = ss.first_seg_num
        for i in range(ss.seg_count):
            linedef = doomwad.linedefs[doomwad.segs[seg_index].linedef_num]
            seg_index = seg_index + 1
            print(f"\t({doomwad.vertices[linedef.vertex_start].x} {doomwad.vertices[linedef.vertex_start].y}), ({doomwad.vertices[linedef.vertex_end].x} {doomwad.vertices[linedef.vertex_end].y})")
    '''

    # convert data to 3DO format
    formatter = ResourceFormatter(doomwad)    
    formatter.format()
    #formatter.print()

    #if args.export:
    save_to = args.out + '.bin'
    formatter.export(save_to)

    print("Done\n")
