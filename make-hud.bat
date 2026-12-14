REM run from root directory
3it to-cel --bpp 1 --coded true --packed true assets\hud\healthfg.bmp -o takeme\Assets\HUD\HealthFG.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\healthbg.bmp -o takeme\Assets\HUD\HealthBG.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\armorfg.bmp -o takeme\Assets\HUD\ArmorFG.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\armorbg.bmp -o takeme\Assets\HUD\ArmorBG.cel
3it to-cel --bpp 4 --coded true --packed true assets\hud\keysbg.bmp -o takeme\Assets\HUD\KeysBG.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\redkey.bmp -o takeme\Assets\HUD\RedKey.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\bluekey.bmp -o takeme\Assets\HUD\BlueKey.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\yellowkey.bmp -o takeme\Assets\HUD\YellowKey.cel
3it to-cel --bpp 1 --coded true --packed true assets\hud\purplekey.bmp -o takeme\Assets\HUD\PurpleKey.cel
3it to-cel --bpp 4 --coded true --packed false assets\hud\digits.bmp -o takeme\Assets\HUD\Digits.cel
3it to-cel --bpp 1 --coded true --packed false assets\hud\mapcanvas.bmp -o takeme\Assets\HUD\MapCanvas.cel
3it to-cel --bpp 1 --coded true --packed false assets\hud\playericon.bmp -o takeme\Assets\HUD\PlayerIcon.cel
3it to-cel --bpp 4 --coded true --packed true assets\hud\save.bmp -o takeme\Assets\HUD\Save.cel

3it to-cel --bpp 4 --coded true --packed true assets\hud\load\load_1.bmp -o assets\hud\load\load_1.cel
3it to-cel --bpp 4 --coded true --packed true assets\hud\load\load_2.bmp -o assets\hud\load\load_2.cel
3it to-cel --bpp 4 --coded true --packed true assets\hud\load\load_3.bmp -o assets\hud\load\load_3.cel
3it to-cel --bpp 4 --coded true --packed true assets\hud\load\load_4.bmp -o assets\hud\load\load_4.cel
type assets\hud\load\load_1.cel assets\hud\load\load_2.cel assets\hud\load\load_3.cel assets\hud\load\load_4.cel > takeme\Assets\HUD\Load.cel
del assets\hud\load\load_1.cel
del assets\hud\load\load_2.cel
del assets\hud\load\load_3.cel
del assets\hud\load\load_4.cel

3it to-cel --bpp 1 --coded true --packed true assets\hud\clear.bmp -o assets\hud\Clear.cel
type assets\hud\Clear.cel assets\hud\Clear.cel assets\hud\Clear.cel assets\hud\Clear.cel assets\hud\Clear.cel > takeme\Assets\HUD\Clearcels.cel
del assets\hud\Clear.cel

3it to-cel --bpp 1 --coded true --packed true assets\hud\pal.bmp -o takeme\Assets\HUD\Pal.cel

3it to-cel --bpp 8 --packed true --coded true assets\hud\splatter\splat1.bmp -o assets\hud\splatter\splat1.cel
3it to-cel --bpp 8 --packed true --coded true assets\hud\splatter\splat2.bmp -o assets\hud\splatter\splat2.cel
3it to-cel --bpp 8 --packed true --coded true assets\hud\splatter\splat3.bmp -o assets\hud\splatter\splat3.cel
3it to-cel --bpp 8 --packed true --coded true assets\hud\splatter\splat4.bmp -o assets\hud\splatter\splat4.cel
3it to-cel --bpp 8 --packed true --coded true assets\hud\splatter\splat5.bmp -o assets\hud\splatter\splat5.cel
3it to-cel --bpp 8 --packed true --coded true assets\hud\splatter\splat6.bmp -o assets\hud\splatter\splat6.cel
type assets\hud\splatter\splat1.cel assets\hud\splatter\splat2.cel assets\hud\splatter\splat3.cel assets\hud\splatter\splat4.cel assets\hud\splatter\splat5.cel assets\hud\splatter\splat6.cel > takeme\Assets\HUD\Splatter.cel
del assets\hud\splatter\splat1.cel
del assets\hud\splatter\splat2.cel
del assets\hud\splatter\splat3.cel
del assets\hud\splatter\splat4.cel
del assets\hud\splatter\splat5.cel
del assets\hud\splatter\splat6.cel
