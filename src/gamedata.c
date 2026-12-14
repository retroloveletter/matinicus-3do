/*
    NVRAM is a volume.

    Filenames in NVRAM have a limit of 31 characters. No subdirectories. Filename standard recommended
    by 3DO is: <title name> [<user/level name>]
 */

#include "matinicus.h"
#include "directory.h"
#include "filefunctions.h"
#include "directoryfunctions.h"

// private --------------------------------------------------------------------------------

static Err save_data_file(const char *name, void *data, uint32 data_size)
{
    Item file_item;
    Item io_req_item;
    IOInfo io_info;
    void *temp;
    Err result;
    uint32 num_blocks;
    uint32 block_size;
    uint32 rounded_size;
    FileStatus status;

    lock_disc_drive(); // just in case

    #if DEBUG_MODE 
        printf("Delete old save file %s\n", name);
    #endif 

    // remove file if it was already there
    DeleteFile((char *)name);


    #if DEBUG_MODE 
        printf("Create new save file %s\n", name);
    #endif 

    // create the file again
    result = CreateFile((char *)name);

    if (result >= 0)
    {
        // open file for access
        file_item = OpenDiskFile((char *)name);

        if (file_item >= 0)
        {
            // create IOReq to communicate with the file
            io_req_item = CreateIOReq(NULL, 0, file_item, 0);

            if (io_req_item >= 0)
            {
                // get block size of the file
                memset(&io_info, 0, sizeof(io_info));
                io_info.ioi_Command         = CMD_STATUS;
                io_info.ioi_Recv.iob_Buffer = &status;
                io_info.ioi_Recv.iob_Len    = sizeof(FileStatus);
                result = DoIO(io_req_item, &io_info);

                if (result >= 0)
                {
                    block_size = status.fs.ds_DeviceBlockSize;
                    num_blocks = (data_size + block_size - 1) / block_size;

                    // allocate the blocks we need for this file
                    io_info.ioi_Command         = FILECMD_ALLOCBLOCKS;
                    io_info.ioi_Recv.iob_Buffer = NULL;
                    io_info.ioi_Recv.iob_Len    = 0;
                    io_info.ioi_Offset          = num_blocks;
                    result = DoIO(io_req_item, &io_info);

                    if (result >= 0)
                    {
                        // tell the system how many bytes for this file
                        memset(&io_info,0,sizeof(io_info));
                        io_info.ioi_Command         = FILECMD_SETEOF;
                        io_info.ioi_Offset          = data_size;
                        result = DoIO(io_req_item, &io_info);

                        if (result >= 0)
                        {
                            rounded_size = 0;
                            if (data_size >= block_size)
                            {
                                // If we have more than one block's worth of data, write as much of it as possible.

                                rounded_size = (data_size / block_size) * block_size;
                                io_info.ioi_Command         = CMD_WRITE;
                                io_info.ioi_Send.iob_Buffer = (void *)data;
                                io_info.ioi_Send.iob_Len    = rounded_size;
                                io_info.ioi_Offset          = 0;
                                result = DoIO(io_req_item, &io_info);

                                data      = (void *)((uint32)data + rounded_size);
                                data_size -= rounded_size;
                            }

                            if ((result >= 0) && data_size)
                            {
                                // if the amount of data left isn't as large
                                // as a whole block, we must allocate a memory
                                // buffer of the size of the block, copy the
                                // rest of the data into it, and write the
                                // buffer to disk.

                                temp = AllocMem(block_size,MEMTYPE_DMA | MEMTYPE_FILL);

                                if (temp)
                                {
                                    memcpy(temp,data,data_size);
                                    io_info.ioi_Command         = CMD_WRITE;
                                    io_info.ioi_Send.iob_Buffer = temp;
                                    io_info.ioi_Send.iob_Len    = block_size;
                                    io_info.ioi_Offset          = rounded_size;
                                    result = DoIO(io_req_item, &io_info);

                                    FreeMem(temp,block_size);

                                    #if DEBUG_MODE 
                                        printf("Save file %s completed\n", name);
                                    #endif 
                                }
                                else
                                {
                                    result = NOMEM;
                                }
                            }
                        }
                    }
                }

                DeleteIOReq(io_req_item);
            }
            else
            {
                result = io_req_item;
            }

            CloseDiskFile(file_item);
        }
        else
        {
            result = file_item;
        }

        // don't leave a potentially corrupt file around
        if (result < 0)
            DeleteFile((char *)name);
    }       

    unlock_disc_drive();
    
    return (result);
}

// public ---------------------------------------------------------------------------------

gamedb_tp gamedb;

void init_gamedata(void)
{
    gamedb = (gamedb_tp) AllocMem(sizeof(gamedb_t), MEMTYPE_DRAM);
    GD_CLEAR_ALL();
}

void gd_delete_game(savefile_tp save_file)
{
    if (save_file->abs_path[0] == '\0')
        return;

    #if DEBUG_MODE 
        printf("Delete game %s\n", save_file->abs_path);
    #endif 

    DeleteFile((char *)save_file->abs_path); 
}

void gd_get_savefile_meta(savefile_t list[MAX_SAVEFILES])
{
    unsigned char i, j;
    DirectoryEntry de;
    Directory *dir;

    #if DEBUG_MODE
        printf("Load game savefile data.\n");
    #endif

    // clear list first
    for (i = 0; i < MAX_SAVEFILES; i++)
    {
        list[i].abs_path[0] = '\0';
    }

    i = 0;

    lock_disc_drive();

    // scan nvram
    dir = OpenDirectoryPath("/NVRAM");

    if (dir)
    {
        while (ReadDirectory(dir, &de) >= 0)
        {
            #if DEBUG_MODE
                printf("check save file %s: ", de.de_FileName);
            #endif        

            // is this our game file?
            if (strstr(de.de_FileName, GAMESAVE_PREFIX) != NULL)
            {          
                #if DEBUG_MODE 
                    printf("[OK]\n");
                    if (i >= MAX_SAVEFILES)
                        printf("Error! gd_get_savefile_meta() - MAX_SAVEFILES exceeded.\n");
                #endif 

                // this is a save file
                strcpy(list[i].filename, de.de_FileName);

                // we need to parse out up to 3 characters past the game title and skip postfix digits
                for (j = strlen(GAMESAVE_PREFIX); j < strlen(de.de_FileName); j++)
                {
                    if (de.de_FileName[j] >= '0' && de.de_FileName[j] <= '9')
                        break; // done

                    list[i].display_name[j-strlen(GAMESAVE_PREFIX)] = de.de_FileName[j];
                }

                list[i].display_name[j-strlen(GAMESAVE_PREFIX)] = '\0';                
                sprintf(list[i].abs_path, "/NVRAM/%s", list[i].filename);

                ++i;
            }
        }

        CloseDirectory(dir);        
    }
    else
    {
        printf("OpenDirectory() failed\n");
    }

    unlock_disc_drive();
}

void gd_gen_save_filename(char *dest, char *user)
{
    DirectoryEntry de;
    Directory *dir;
    unsigned char postfix = 0;
    bool repeat;
    char temp[MAX_SAVEFILE_LEN];

    lock_disc_drive();

    do
    {
        repeat = FALSE;
        dir = OpenDirectoryPath("/NVRAM");

        if (dir)
        {
            // desired filename
            sprintf(temp, "%s%s%d", GAMESAVE_PREFIX, user, postfix);

            // scan nvram files
            // inc trailing number if collision occurs
            while (ReadDirectory(dir, &de) >= 0)
            {
                if (strcmp(de.de_FileName, temp) == 0)
                {
                    // collision, inc postfix and try again
                    ++postfix;
                    repeat = TRUE;
                    break;             
                }
            }

            CloseDirectory(dir);        
        }
        else
        {
            printf("OpenDirectory() failed\n");
        }
    } while (repeat);

    unlock_disc_drive();

    sprintf(dest, "/NVRAM/%s", temp);
}

void gd_save_game(void)
{
    int32 i;

    gamedb->start_map_num = CURRENT_MAP->map_num;
    gamedb->player_health = player.thing->health;
    gamedb->player_armor = player.thing->armor;
    gamedb->inventory_items = player.inventory_items;
    gamedb->active_weapon = player.weapon_type;
    gamedb->player_pos[X_AXIS] = THING_WX(player.thing);
    gamedb->player_pos[Y_AXIS] = THING_WY(player.thing);
    gamedb->player_pos[Z_AXIS] = THING_WZ(player.thing);
    gamedb->player_angles[X_AXIS] = player.thing->pov.angles[X_AXIS];
    gamedb->player_angles[Y_AXIS] = player.thing->pov.angles[Y_AXIS];
    gamedb->player_angles[Z_AXIS] = player.thing->pov.angles[Z_AXIS];

    for (i = 0; i < MAX_AMMO_TYPES; i++)
        gamedb->ammo_counts[i] = ammo_table[i];

    #if DEBUG_MODE
        printf("Skybox setting: %d\n", gamedb->eng_rflags);
    #endif

    if ((i = save_data_file(eng_core.nvram_filename, (void*)gamedb, sizeof(gamedb_t))) >= 0)
    {
        #if DEBUG_MODE
            printf("Saved %d bytes to NVRAM\n", sizeof(gamedb_t));
        #endif
    }
    else
    {
        // handle error
        printf("error %d\n", i);
    }
}

void gd_load_game(void)
{
    int32 i;
    char *file_data = load_file(eng_core.nvram_filename, &i);

    if (file_data == NULL)
    {
        printf("Error! gd_load_game() - no save file found.\n");
    }
    else 
    {
        ASSERT(i == sizeof(gamedb_t), "NVRAM file byte mismatch.\n");

        memcpy((void*)gamedb, (void*)file_data, i);
        free_file(file_data, i);
        eng_core.start_map_num = gamedb->start_map_num;

        #if DEBUG_MODE
            printf("Starting map number %d\n", gamedb->start_map_num);
        #endif
    }
}

bool gd_mem_check(void)
{
    int32 error;
    
    if ((error = save_data_file(eng_core.nvram_filename, (void*)gamedb, sizeof(gamedb_t))) >= 0)
    {
        // no error
        DeleteFile((char *)eng_core.nvram_filename); 
        return(TRUE);
    }

    // error, save_data_file() will clean up the file so we can just return here
    return(FALSE);
}

void gd_check_cheats(void)
{
    char filename[MAX_SAVEFILE_USER_LEN];
    char *cptr1, *cptr2;
    char c;

    #if DEBUG_MODE 
        printf("Checking cheat codes: %s\n", eng_core.nvram_filename);
    #endif 

    // parse out filename 

    cptr1 = &eng_core.nvram_filename[strlen("/NVRAM") + strlen(GAMESAVE_PREFIX) + 1];
    cptr2 = filename;

    while (*cptr1 != '\0')
    {
        c = *cptr1++;

        // skip trailing digits 
        if (c >= '0' && c <= '9')       
            continue;

        *cptr2++ = c;
    }

    *cptr2 = '\0';

    // compare with codes

    // all weapons and max armor
    if (!strcmp(filename, "WHISKY"))
    {
        uint32 i;

        #if DEBUG_MODE 
            printf("WHISKY cheat activated\n");
        #endif 

        for (i = 0; i < MAX_AMMO_TYPES; i++)
        {
            if (i == MINE_AMMO)
                ammo_table[i] = 6;
            else
                ammo_table[i] = MAX_AMMO;
        }

        player.thing->armor = MAX_ARMOR;

        player.inventory_items |= (PL_ALL_KEY_ITEMS|PL_ALL_WEAPON_ITEMS);
		set_weapon(W_MGUN);

        play_sfx(SFX_POWER, 100, 0);

        /*
        for (i = 0; i < W_MAX; i++)
        {
            if (weapon_info[i].imask > 0)
            {
                SET_FLAG(player.inventory_items, weapon_info[i].imask);
                #if DEBUG_MODE
                    printf("Giving player weapon %d\n", i);
                #endif
            }
        }
        */
    }
    #if 0
    else if (!strcmp(filename, "VLP"))
    {
        #if DEBUG_MODE 
            printf("VLP code detected, what to do?\n");
        #endif 
    }
    #endif
}

#if 0
// this code is bugged
// I think if you delete a file, it breaks the rest of the iteration and other files may get skipped
// to fix, I believe you should restart the loop and open the directory fresh, if a file is deleted
void gd_delete_savefiles(void)
{
    DirectoryEntry de;
    Directory *dir;
    char path[ABS_MAX_SAVEFILE_LEN];

    dir = OpenDirectoryPath("/NVRAM");

    if (dir)
    {
        while (ReadDirectory(dir, &de) >= 0)
        {
            // is this our game file?
// printf("%s\n", de.de_FileName);
            if (strstr(de.de_FileName, GAMESAVE_PREFIX) != NULL)
            {                
                sprintf(path, "/NVRAM/%s", de.de_FileName);
// printf("delete file %s\n", path);
                DeleteFile((char*)path);
            }
        }

        CloseDirectory(dir);        
    }
    else
    {
        printf("OpenDirectory() failed\n");
    }
}
#endif 

#if 0
// replaced with macro
// see this implementation to better understand logic as macro is compact
void gd_mark_seen(unsigned char sector_index)
{
    unsigned char *seen_ptr = (unsigned char*) gamedb.seen_sectors[CURRENT_MAP->map_num];
    unsigned char fine_offset;
    // seen_ptr has access to 8 words, or 256 bits / sectors
    // each bit represents a sector's seen state
    // 0 = unseen
    // 1 = seen
    // all data is reset to zero upon engine startup
    // NVRAM will later restore it

    // offset pointer to the correct byte
    seen_ptr += (sector_index >> 3); // divide by 8

    // get the fine offset into byte
    // fine_offset = sector_index % 8;
    fine_offset = sector_index & (8-1); // faster way, same as n % 8

    // flip bit to 1, a value of 1 = seen
    *seen_ptr |= 1 << (7 - fine_offset); // sector bits are linear from left to right, hence the reverse shift
}
#endif

#if 0
void gd_dump_sectors(void)
{
    uint32 i;

    printf("gd_dump_sectors\n");

    printf("map %d\n", CURRENT_MAP->map_num);
    for (i = 0; i < 8; i++)
    {
        printf("%u\n", gamedb->seen_sectors[CURRENT_MAP->map_num][i]);
    }      
}
#endif