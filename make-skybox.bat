3it to-cel assets\skybox\skybox1.bmp --bpp 4 --packed true --coded true -o assets\skybox\skybox1.cel
3it to-cel assets\skybox\skybox2.bmp --bpp 4 --packed true --coded true -o assets\skybox\skybox2.cel
3it to-cel assets\skybox\skybox3.bmp --bpp 4 --packed true --coded true -o assets\skybox\skybox3.cel

type assets\skybox\skybox1.cel assets\skybox\skybox2.cel assets\skybox\skybox3.cel > assets\skybox\skybox.cel

move assets\skybox\skybox.cel takeme\assets\

del assets\skybox\skybox1.cel
del assets\skybox\skybox2.cel
del assets\skybox\skybox3.cel