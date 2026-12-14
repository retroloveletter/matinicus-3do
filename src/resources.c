#include "matinicus.h"
#include "filestreamfunctions.h"

// public 

Item disc_lock_sem = -1;

void load_game_sounds(void)
{
	int32 i;
	char path[24];

	lock_disc_drive();

	for (i = 0; i < SFX_MAX; i++)
	{
		sprintf(path, "Assets/SFX/S%02d.aiff", i);
		load_sfx(path);
	}

	unlock_disc_drive();
}

Stream *open_disk_stream(char *path)
{
	Stream *strm;

	lock_disc_drive();

	strm = OpenDiskStream(path, 0);

	if (strm == NULL)
		printf("OpenDiskStream() failure %s\n", path);

	unlock_disc_drive();

	return(strm);
}

void close_disk_stream(Stream *strm)
{
	CloseDiskStream(strm);
}

void read_stream(Stream *strm, void *buffer, int32 n_bytes)
{
	lock_disc_drive(); // just in case
	ASSERT(n_bytes <= SCRATCH_BUFFER_SIZE, "stream read too large");
	ASSERT(ReadDiskStream(strm, buffer, n_bytes) == n_bytes, "ReadDiskStream()");
	unlock_disc_drive();
}

char *load_file(char *path, int32 *buffer_length)
{
	Stream *strm;
	char *buffer;

	lock_disc_drive();

	#if DEBUG_MODE
		printf("loading %s\n", path);
	#endif

	strm = OpenDiskStream(path, 0);

	// ASSERT((strm != NULL), "OpenDiskStream()");	
	if (strm == NULL)
	{
		printf("OpenDiskStream() failure %s\n", path);
		unlock_disc_drive();
		return(NULL);
	}

	*buffer_length = strm->st_FileLength;	

	buffer = (char*) AllocMem(*buffer_length, MEMTYPE_VRAM);

	ASSERT(ReadDiskStream(strm, buffer, *buffer_length) > 0, "ReadDiskStream()");	

	CloseDiskStream(strm);

	unlock_disc_drive();

	return(buffer);
}

void free_file(char *buffer, int32 buffer_length)
{
	if (buffer && buffer_length > 0)
	{
		FreeMem(buffer, buffer_length);
	}
	else 
	{
		#if DEBUG_MODE
			printf("invalid input file to free\n");
		#endif 
	}

	buffer = NULL;

	ScavengeMem();
}

CCB *load_cel(char *path, uint32 mem_type_bits)
{
	CCB *cel = 0;

	lock_disc_drive();

	#if DEBUG_MODE 
		printf("loading %s\n", path);
	#endif

	cel = (CCB*) LoadCel(path, mem_type_bits);
	
	unlock_disc_drive();

	ASSERT(cel, "LoadCel()");

	return(cel);
}

void init_disc_lock(void)
{
    disc_lock_sem = CreateSemaphore("disc_lock_sem", KernelBase->kb_CurrentTask->t.n_Priority);
}

void lock_disc_drive(void)
{
	if (disc_lock_sem < 0)
		printf("Error! Invalid semaphore in use!\n");

    LockSemaphore(disc_lock_sem, SEM_WAIT);
}

void unlock_disc_drive(void)
{
    UnlockSemaphore(disc_lock_sem);
}
