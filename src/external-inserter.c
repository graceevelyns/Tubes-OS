#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "header/filesystem/ext2.h"
#include "header/driver/disk.h"
#include "header/stdlib/string.h"

// Global variable
uint8_t *image_storage;
uint8_t *file_buffer;
uint8_t *read_buffer;

void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    for (int i = 0; i < block_count; i++) {
        memcpy(
            (uint8_t*) ptr + BLOCK_SIZE*i, 
            image_storage + BLOCK_SIZE*(logical_block_address+i), 
            BLOCK_SIZE
        );
    }
}

void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    for (int i = 0; i < block_count; i++) {
        memcpy(
            image_storage + BLOCK_SIZE*(logical_block_address+i), 
            (uint8_t*) ptr + BLOCK_SIZE*i, 
            BLOCK_SIZE
        );
    }
}



void print_list_directory(uint32_t inode) {
    struct EXT2Inode node;
    read_inode(&node, inode);
    
    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, node.i_block[0], 1);
    
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
        if (entry->inode != 0) {
            printf("Inode: %u, Name: %.*s\n", entry->inode, entry->name_len, get_entry_name(entry));
        }
        entry = get_next_directory_entry(entry);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "inserter: ./inserter <file to insert> <parent cluster index> <storage>\n");
        exit(1);
    }

    bool is_replace = false;

    if (argc > 4) {
        if (strcmp(argv[4], "-r", strlen(argv[4])) == 0) {
            is_replace = true;
        }
    }

    // Read storage into memory, requiring 4 MB memory
    image_storage = malloc(4*1024*1024);
    file_buffer   = malloc(4*1024*1024);
    read_buffer   = malloc(4*1024*1024);
    FILE *fptr    = fopen(argv[3], "r");
    fread(image_storage, 4*1024*1024, 1, fptr);
    fclose(fptr);

    // Read target file, assuming file is less than 4 MiB
    FILE *fptr_target = fopen(argv[1], "r");
    long filesize   = 0;
    if (fptr_target == NULL)
        filesize = 0;
    else {
        fread(file_buffer, 4*1024*1024, 1, fptr_target);
        fseek(fptr_target, 0, SEEK_END);
        filesize = ftell(fptr_target);
        fclose(fptr_target);
    }

    printf("Filename : %s\n",  argv[1]);
    printf("Filesize : %ld bytes\n", filesize);

    // EXT2 operations
    initialize_filesystem_ext2();
    char *name = argv[1];
    uint8_t filename_length = strlen(argv[1]);
    struct EXT2DriverRequest request;
    struct EXT2DriverRequest reqread;
    printf("Filename       : %s\n", name);
    printf("Filename length: %u\n", filename_length);

    request.buf = file_buffer;
    request.buffer_size = filesize;
    request.name = name;
    request.name_len = filename_length;
    request.is_directory = false;
    sscanf(argv[2], "%u", &request.parent_inode);
    sscanf(argv[1], "%s", request.name);

    reqread = request;
    reqread.buf = read_buffer;
    uint32_t bytes_read_for_verify = 0;
    int retcode = read(&reqread, &bytes_read_for_verify);
    bool is_shell = strcmp(request.name, "shell", 5) == 0;
    if (retcode == 0 || is_shell) {
        bool same = true;
        for (uint32_t i = 0; i < filesize; i++)
        {
            if (read_buffer[i] != file_buffer[i])
            {
                // printf("at i: %d\n",i);
                // printf("read_buffer[i]: %c %c %02x %02x\n",read_buffer[i], read_buffer[i+1],read_buffer[i], read_buffer[i+1]);
                // printf("file_buffer[i]: %c %c %02x %02x\n",file_buffer[i], read_buffer[i+1], file_buffer[i], read_buffer[i+1]);
                // if(i > 0){
                //     printf("read_buffer[i-1]: %c\n",read_buffer[i-1]);
                //     printf("file_buffer[i-1]: %c\n",file_buffer[i-1]);
                // }

                // // print the next 100 hex after i
                // printf("read_buffer[i..i+99]: \n");
                // for (int k = i; k < i + 100; k++) {
                //     printf("%02x ", read_buffer[k]);
                // }
                // printf("\n");

                // printf("file_buffer[i..i+99]: \n");
                // for (int k = i; k < i + 100; k++) {
                //     printf("%02x ", file_buffer[k]);
                // }
                // printf("\n");

                printf("not same\n");

                // printf("read_buffer before: \n");
                // for(int k = i-100; k <= i; k++){
                //     printf("%02x",read_buffer[k]);
                // }
                // printf("\n");
                // printf("file_buffer before: \n");
                // for(int k = i-100; k <= i; k++){
                //     printf("%02x",file_buffer[k]);
                // }
                // printf("\n");
                // printf("read_buffer after: \n");
                // for(int k = i+512; k <= i + 512 + 100; k++){
                //     printf("%02x",read_buffer[k]);
                // }
                // printf("\n");
                // printf("file_buffer after: \n");
                // for(int k = i+512; k <= i + 512 + 100; k++){
                //     printf("%02x",file_buffer[k]);
                // }
                // printf("\n");

                // for(int i = 0; i < strlen(read_buffer); i++){
                //     printf("%c",read_buffer[i]);
                // }
                // same = false;
                break;
            }
        }
        if (same)
        {
            printf("same\n");
        }
    }

    retcode = write(&request);
    if (retcode == 1 && is_replace)
    {
        retcode = delete (request);
        retcode = write(&request);
    }
    if (retcode == 0) {
        puts("Write success");
        // Create a new read request to verify the written file
        uint32_t target_inode = get_target_inode(request.parent_inode, request.name, request.name_len);
        if (target_inode > 0) {
            // uint32_t blocks_written = get_blocks_written(target_inode);
            // printf("Target inode: %u, Blocks written: %u, Bytes written: %u\n", target_inode, blocks_written, blocks_written * BLOCK_SIZE);
            printf("\nTarget inode: %u\n", target_inode);
            uint32_t direct_blocks = count_direct_blocks(target_inode);
            uint32_t indirect_blocks = count_indirect_blocks(target_inode);
            uint32_t doubly_indirect_blocks = count_doubly_indirect_blocks(target_inode);
            uint32_t triply_indirect_blocks = count_triply_indirect_blocks(target_inode);
            uint32_t total_blocks = direct_blocks + indirect_blocks + doubly_indirect_blocks + triply_indirect_blocks;
            printf("Direct blocks: %u, Indirect blocks: %u, Doubly indirect blocks: %u, Triply indirect blocks: %u\n", 
                   direct_blocks, indirect_blocks, doubly_indirect_blocks, triply_indirect_blocks);
            printf("Total blocks: %u\n", total_blocks);
            printf("Total bytes written: %u bytes\n", total_blocks * BLOCK_SIZE);

            struct EXT2Inode written_inode;
            read_inode(&written_inode, target_inode);
            printf("\nWritten inode mode: %04x\n", written_inode.i_mode);
            printf("Written inode size: %u bytes\n", written_inode.i_size);
            printf("Written inode blocks: %u\n", written_inode.i_blocks);
            printf("Written inode block addresses:\n");
            for (int i = 0; i < 15; i++) {
                if (written_inode.i_block[i] != 0) {
                    printf("Block %d: %u (0x%x)\n", i, written_inode.i_block[i], written_inode.i_block[i]*BLOCK_SIZE);
                }
            }

            struct EXT2DriverRequest read_request;
            memset(read_buffer, 0, 4 * 1024 * 1024);
            read_request.buf = read_buffer;
            // read_request.buffer_size = 4 * 1024 * 1024; // 4 MiB
            // read_request.buffer_size = 855040;
            read_request.buffer_size = filesize;
            read_request.name = request.name;
            read_request.name_len = request.name_len;
            read_request.is_directory = false;
            read_request.parent_inode = request.parent_inode;

            uint32_t bytes_read_for_recursive_insert = 0;
            int read_retcode = read(&read_request, &bytes_read_for_recursive_insert);

            if (read_retcode == 0) {
                printf("Read success, read %u bytes\n", read_request.buffer_size);
                // Print the first 64 bytes of the read buffer
                printf("Read buffer (first 64 bytes): ");
                for (int i = 0; i < 64 && i < read_request.buffer_size; i++) {
                    printf("%02x ", read_buffer[i]);
                }
                // check if the read buffer is same as the file buffer
                bool is_same = true;
                int i;
                for (i = 0; i < filesize; i++) {
                    if (read_buffer[i] != file_buffer[i]) {
                        printf("\nMismatch at byte %d: read_buffer[%d] = %02x, file_buffer[%d] = %02x\n", 
                               i, i, read_buffer[i], i, file_buffer[i]);
                        is_same = false;
                        break;
                    }
                }
                if (is_same) {
                    printf("\nRead buffer is same as file buffer\n");
                } else {
                    printf("\nRead buffer is NOT same as file buffer\n");
                    printf("Read buffer (first 64 bytes after mismatch): ");
                    for (int j = i; j < i + 64 && j < read_request.buffer_size; j++) {
                        printf("%02x ", read_buffer[j]);
                    }
                    printf("\nFile buffer (first 64 bytes after mismatch): ");
                    for (int j = i; j < i + 64 && j < filesize; j++) {
                        printf("%02x ", file_buffer[j]);
                    }
                    printf("\n");
                    printf("\nRead buffer (64 bytes before mismatch): ");
                    for (int j = i - 64; j < i && j >= 0; j++) {
                        printf("%02x ", read_buffer[j]);
                    }
                    printf("\nFile buffer (64 bytes before mismatch): ");
                    for (int j = i - 64; j < i && j >= 0; j++) {
                        printf("%02x ", file_buffer[j]);
                    }

                    // write the read buffer to a txt for debugging
                }
                FILE *debug_fptr = fopen("read_buffer_debug.txt", "w");
                if (debug_fptr != NULL) {
                    for (int j = 0; j < read_request.buffer_size; j++) {
                        fprintf(debug_fptr, "%c", read_buffer[j]);
                    }
                    fclose(debug_fptr);
                    printf("\nRead buffer written to read_buffer_debug.txt\n");
                } else {
                    printf("\nFailed to write read buffer to read_buffer_debug.txt\n");
                }
            } else {
                printf("Read failed with error code: %d\n", read_retcode);
            }
        }
    }
    else if (retcode == 1)
        puts("Error: File/folder name already exist");
    else if (retcode == 2)
        puts("Error: Invalid parent node index");
    else
        puts("Error: Unknown error");

    // Print the directory listing of the parent inode
    printf("\nDirectory listing of parent inode %u:\n", request.parent_inode);
    print_list_directory(request.parent_inode);

    // Write image in memory into original, overwrite them
    fptr = fopen(argv[3], "w");
    fwrite(image_storage, 4 * 1024 * 1024, 1, fptr);
    fclose(fptr);

    return 0;
}