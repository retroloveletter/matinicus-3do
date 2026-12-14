3it to-imag assets\title\main_bg.bmp -o takeme\Assets\Title\MainBG.imag
3it to-cel --bpp 16 --packed false --coded false assets\title\main_bg_pal.bmp -o takeme\Assets\Title\MainBGPAL.cel

3it to-cel assets\title\cursor.bmp --bpp 4 --packed true --coded true -o takeme\Assets\Title\Cursor.cel

3it to-cel assets\title\main\main_menu.bmp --bpp 4 --packed true --coded true -o assets\title\main\MainMenu.cel
3it to-cel assets\title\main\saves_full.bmp --bpp 4 --packed true --coded true -o assets\title\main\SavesFull.cel
type assets\title\main\MainMenu.cel assets\title\main\SavesFull.cel > takeme\Assets\Title\MainCelList.cel
del assets\title\main\MainMenu.cel
del assets\title\main\SavesFull.cel

3it to-cel assets\title\load\load_game.bmp --bpp 4 --packed true --coded true -o assets\title\load\LoadGame.cel
3it to-cel assets\title\load\load_game_sel.bmp --bpp 4 --packed true --coded true -o assets\title\load\LoadGameSel.cel
3it to-cel assets\title\load\confirm.bmp --bpp 4 --packed true --coded true -o assets\title\load\Confirm.cel
type assets\title\load\LoadGame.cel assets\title\load\LoadGameSel.cel assets\title\load\Confirm.cel > takeme\Assets\Title\LoadCelList.cel
del assets\title\load\LoadGame.cel
del assets\title\load\LoadGameSel.cel
del assets\title\load\Confirm.cel

3it to-cel assets\title\newgame\new_game.bmp --bpp 4 --packed true --coded true -o assets\title\newgame\NewGame.cel
3it to-cel assets\title\newgame\nvram_full.bmp --bpp 4 --packed true --coded true -o assets\title\newgame\NvramFull.cel
type assets\title\newgame\NewGame.cel assets\title\newgame\NvramFull.cel > takeme\Assets\Title\NewGameCelList.cel
del assets\title\newgame\NewGame.cel
del assets\title\newgame\NvramFull.cel

3it to-cel assets\title\options\options_menu.bmp --bpp 8 --packed true --coded true -o assets\title\options\OptionsMenu.cel
3it to-cel assets\title\options\slider.bmp --bpp 4 --packed true --coded true -o assets\title\options\SliderMusic.cel
3it to-cel assets\title\options\slider.bmp --bpp 4 --packed true --coded true -o assets\title\options\SliderSens.cel
type assets\title\options\OptionsMenu.cel assets\title\options\SliderMusic.cel assets\title\options\SliderSens.cel > takeme\Assets\Title\OptionsCelList.cel
del assets\title\options\OptionsMenu.cel
del assets\title\options\SliderMusic.cel
del assets\title\options\SliderSens.cel

3it to-imag assets\title\credits_bg.bmp -o takeme\Assets\Title\CreditsBG.imag
3it to-cel --bpp 16 --packed false --coded false assets\title\credits_bg_pal.bmp -o takeme\Assets\Title\CreditsBGPAL.cel

3it to-banner assets\title\banner.bmp -o takeme\BannerScreen

