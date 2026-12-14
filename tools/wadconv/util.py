class Vertex2:
    def __init__(self, x=0, y=0):
        self.x = x 
        self.y = y

class Vertex3:
    def __init__(self, x=0, y=0, z=0):
        self.x = x 
        self.y = y 
        self.z = z

class Edge:
    def __init__(self, sx=0, sy=0, ex=0, ey=0):
        self.start = Vertex2(sx, sy)
        self.end = Vertex2(ex, ey)

class Rect:
    def __init__(self):
        self.x1 = 0
        self.y1 = 0
        self.x2 = 0
        self.y2 = 0  
        
class AABB:
    def __init__(self):
        self.rect = Rect() 
        self.area_width = 0
        self.area_height = 0
      