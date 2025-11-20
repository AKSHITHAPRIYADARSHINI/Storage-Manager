#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <stdbool.h>
#include "storage_mgr.h"
#include <sys/stat.h>
#include <sys/types.h>

static FILE *diskFile = NULL;

void initStorageManager(void) {
    diskFile = NULL;
    printf("Storage Manager Initialized\n");
}

RC createPageFile(char *fileName) {
    if (!fileName) return RC_FILE_NOT_FOUND;
    
    diskFile = fopen(fileName, "wb+");
    if (!diskFile) return RC_FILE_NOT_FOUND;
    
    char *emptyPage = (char *)calloc(PAGE_SIZE, sizeof(char));
    if (!emptyPage) {
        fclose(diskFile);
        return RC_WRITE_FAILED;
    }
    
    size_t writeResult = fwrite(emptyPage, sizeof(char), PAGE_SIZE, diskFile);
    free(emptyPage);
    
    if (writeResult != PAGE_SIZE) {
        fclose(diskFile);
        return RC_WRITE_FAILED;
    }
    
    fclose(diskFile);
    return RC_OK;
}

RC openPageFile(char *fileName, SM_FileHandle *fHandle) {
    if (!fileName || !fHandle) return RC_FILE_NOT_FOUND;
    
    diskFile = fopen(fileName, "rb+");
    if (!diskFile) return RC_FILE_NOT_FOUND;
    
    fseek(diskFile, 0, SEEK_END);
    long fileSize = ftell(diskFile);
    
    fHandle->fileName = fileName;
    fHandle->totalNumPages = (int)ceil((double)fileSize / PAGE_SIZE);
    fHandle->curPagePos = 0;
    fHandle->mgmtInfo = diskFile;
    
    return RC_OK;
}

RC closePageFile(SM_FileHandle *fHandle) {
    if (!fHandle || !fHandle->mgmtInfo) return RC_FILE_NOT_FOUND;
    
    int closeStatus = fclose(fHandle->mgmtInfo);
    if (closeStatus != 0) return RC_FILE_CLOSE_FAILED;
    
    diskFile = NULL;
    return RC_OK;
}

RC destroyPageFile(char *fileName) {
    if (!fileName) return RC_FILE_NOT_FOUND;
    
    if (remove(fileName) != 0) return RC_FILE_NOT_FOUND;
    return RC_OK;
}

RC readBlock(int pageNum, SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle || !memPage || !fHandle->mgmtInfo) 
        return RC_FILE_HANDLE_NOT_INIT;
    
    if (pageNum < 0 || pageNum >= fHandle->totalNumPages)
        return RC_READ_NON_EXISTING_PAGE;
    
    FILE *file = fHandle->mgmtInfo;
    long offset = (long)pageNum * PAGE_SIZE;
    
    if (fseek(file, offset, SEEK_SET) != 0)
        return RC_READ_NON_EXISTING_PAGE;
    
    size_t readResult = fread(memPage, sizeof(char), PAGE_SIZE, file);
    if (readResult != PAGE_SIZE)
        return RC_READ_NON_EXISTING_PAGE;
    
    fHandle->curPagePos = pageNum;
    return RC_OK;
}

int getBlockPos(SM_FileHandle *fHandle) {
    return (fHandle) ? fHandle->curPagePos : -1;
}

RC readFirstBlock(SM_FileHandle *fHandle, SM_PageHandle memPage) {
    return readBlock(0, fHandle, memPage);
}

RC readPreviousBlock(SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle) return RC_FILE_HANDLE_NOT_INIT;
    return readBlock(fHandle->curPagePos - 1, fHandle, memPage);
}

RC readCurrentBlock(SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle) return RC_FILE_HANDLE_NOT_INIT;
    return readBlock(fHandle->curPagePos, fHandle, memPage);
}

RC readNextBlock(SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle) return RC_FILE_HANDLE_NOT_INIT;
    return readBlock(fHandle->curPagePos + 1, fHandle, memPage);
}

RC readLastBlock(SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle) return RC_FILE_HANDLE_NOT_INIT;
    return readBlock(fHandle->totalNumPages - 1, fHandle, memPage);
}

RC writeBlock(int pageNum, SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle || !fHandle->mgmtInfo || !memPage)
        return RC_FILE_HANDLE_NOT_INIT;
        
    if (pageNum < 0 || pageNum >= fHandle->totalNumPages)
        return RC_WRITE_FAILED;
    
    FILE *file = fHandle->mgmtInfo;
    if (fseek(file, pageNum * PAGE_SIZE, SEEK_SET) != 0)
        return RC_WRITE_FAILED;
    
    if (fwrite(memPage, sizeof(char), PAGE_SIZE, file) != PAGE_SIZE)
        return RC_WRITE_FAILED;
    
    fHandle->curPagePos = pageNum;
    return RC_OK;
}

RC writeCurrentBlock(SM_FileHandle *fHandle, SM_PageHandle memPage) {
    if (!fHandle) return RC_FILE_HANDLE_NOT_INIT;
    return writeBlock(fHandle->curPagePos, fHandle, memPage);
}

RC appendEmptyBlock(SM_FileHandle *fHandle) {
    if (!fHandle || !fHandle->mgmtInfo)
        return RC_FILE_HANDLE_NOT_INIT;
    
    char *emptyBlock = (char *)calloc(PAGE_SIZE, sizeof(char));
    if (!emptyBlock) return RC_WRITE_FAILED;
    
    FILE *file = fHandle->mgmtInfo;
    fseek(file, 0, SEEK_END);
    
    size_t writeResult = fwrite(emptyBlock, sizeof(char), PAGE_SIZE, file);
    free(emptyBlock);
    
    if (writeResult != PAGE_SIZE)
        return RC_WRITE_FAILED;
    
    fHandle->totalNumPages++;
    fHandle->curPagePos = fHandle->totalNumPages - 1;
    
    return RC_OK;
}

RC ensureCapacity(int numberOfPages, SM_FileHandle *fHandle) {
    if (!fHandle) return RC_FILE_HANDLE_NOT_INIT;
    
    while (fHandle->totalNumPages < numberOfPages) {
        RC result = appendEmptyBlock(fHandle);
        if (result != RC_OK) return result;
    }
    
    return RC_OK;
}
