#include "rootfs64.h"
#include "ata64.h"
#include "../../kernel/fs/ext2.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SECTOR_SIZE 512u
#define ROOTFS_MAX_FILE (1024u * 1024u + 80u)
#define OVERLAY_FILES 4u
#define OVERLAY_NAME 64u
#define OVERLAY_TOTAL (OVERLAY_FILES * ROOTFS_MAX_FILE)

struct overlay_entry { char name[OVERLAY_NAME]; uint32_t size; uint32_t offset; uint8_t used; };
static struct yn_ext2 rootfs;
static uint32_t partition_lba,partition_sectors;
static int mounted;
static char cwd[YN_EXT2_PATH_MAX]="/home/root";
static struct overlay_entry overlay[OVERLAY_FILES];
static uint8_t overlay_data[OVERLAY_TOTAL];

static int disk_read_block(void *context,uint32_t block,void *buffer,size_t length){
    (void)context;
    if(length!=1024u||block>partition_sectors/2u)return -1;
    uint64_t lba=(uint64_t)partition_lba+(uint64_t)block*2u;
    if(lba+2u>partition_lba+partition_sectors)return -1;
    return yn_ata64_read((uint32_t)lba,2u,buffer);
}
static int disk_write_sectors(uint32_t lba,uint32_t count,const void *buffer){
    return yn_ata64_write(lba,count,buffer);
}
static int valid_name(const char *name){
    if(!name||!*name||strlen(name)>=OVERLAY_NAME)return 0;
    for(const char *p=name;*p;p++)if(*p=='/'||*p=='\\'||(unsigned char)*p<32)return 0;
    return 1;
}
static int normalize(const char *input,char *out,size_t cap){
    if(!input||!out||!cap)return -1;
    char joined[YN_EXT2_PATH_MAX];
    if(input[0]=='/') { if(strlen(input)>=sizeof(joined))return -1;strcpy(joined,input); }
    else { size_t a=strlen(cwd),b=strlen(input);if(a+b+2>sizeof(joined))return -1;strcpy(joined,cwd);if(a>1)strcat(joined,"/");strcat(joined,input); }
    char *parts[64];size_t count=0;char *p=joined;
    while(*p){while(*p=='/')p++;if(!*p)break;char *start=p;while(*p&&*p!='/')p++;if(*p)*p++=0;
        if(!strcmp(start,"."))continue;
        if(!strcmp(start,"..")){if(count)count--;continue;}
        if(count==64)return -1;parts[count++]=start;
    }
    size_t used=0;out[used++]='/';
    for(size_t i=0;i<count;i++){size_t n=strlen(parts[i]);if(used+n+(i+1<count?1:0)>=cap)return -1;memcpy(out+used,parts[i],n);used+=n;if(i+1<count)out[used++]='/';}
    out[used]=0;return 0;
}
static const char *basename_of(const char *path){const char *n=path;for(const char *p=path;*p;p++)if(*p=='/')n=p+1;return n;}
static int overlay_find(const char *name){for(unsigned i=0;i<OVERLAY_FILES;i++)if(overlay[i].used&&!strcmp(overlay[i].name,name))return (int)i;return -1;}

int yn_rootfs_init(void){
    mounted=0;memset(overlay,0,sizeof(overlay));
    if(yn_ata64_init()!=0)return -1;
    uint8_t mbr[SECTOR_SIZE];if(yn_ata64_read(0,1,mbr)!=0||mbr[510]!=0x55||mbr[511]!=0xaa)return -1;
    int found=0;
    for(unsigned i=0;i<4;i++){const uint8_t *p=mbr+446+i*16;uint8_t type=p[4];uint32_t start=(uint32_t)p[8]|((uint32_t)p[9]<<8)|((uint32_t)p[10]<<16)|((uint32_t)p[11]<<24);uint32_t count=(uint32_t)p[12]|((uint32_t)p[13]<<8)|((uint32_t)p[14]<<16)|((uint32_t)p[15]<<24);
        if(type==0x83&&start&&count){partition_lba=start;partition_sectors=count;found=1;break;}}
    if(!found)return -1;
    if(yn_ext2_mount(&rootfs,disk_read_block,NULL,partition_sectors/2u)!=0)return -1;
    struct yn_ext2_inode root;
    if(yn_ext2_lookup(&rootfs,"/",&root,NULL)!=0)return -1;
    mounted=1;return 0;
}
int yn_rootfs_read(const char *path,void *buffer,size_t capacity,size_t *size_out){
    if(size_out)*size_out=0;if(!mounted||!buffer)return -1;
    char full[YN_EXT2_PATH_MAX];if(normalize(path,full,sizeof(full))!=0)return -1;
    if(!strncmp(full,"/exf/",5)){int i=overlay_find(full+5);if(i>=0){if(overlay[i].size>capacity)return -1;memcpy(buffer,overlay_data+overlay[i].offset,overlay[i].size);if(size_out)*size_out=overlay[i].size;return 0;}}
    struct yn_ext2_inode inode;if(yn_ext2_lookup(&rootfs,full,&inode,NULL)!=0||inode.size>capacity)return -1;
    if(yn_ext2_read_file(&rootfs,&inode,0,buffer,inode.size)!=0)return -1;
    if(size_out)*size_out=inode.size;return 0;
}
int yn_rootfs_copy_to_exf(const char *source,const char *destination_directory){
    if(!mounted||!source||!destination_directory||strcmp(destination_directory,"/exf")!=0)return -1;
    char full[YN_EXT2_PATH_MAX];if(normalize(source,full,sizeof(full))!=0)return -1;
    const char *name=basename_of(full);if(!valid_name(name))return -1;
    struct yn_ext2_inode inode;if(yn_ext2_lookup(&rootfs,full,&inode,NULL)!=0||inode.size==0||inode.size>ROOTFS_MAX_FILE)return -1;
    int slot=overlay_find(name);if(slot<0){for(unsigned i=0;i<OVERLAY_FILES;i++)if(!overlay[i].used){slot=(int)i;break;}}
    if(slot<0)return -1;
    uint32_t offset=(uint32_t)slot*ROOTFS_MAX_FILE;
    if(yn_ext2_read_file(&rootfs,&inode,0,overlay_data+offset,inode.size)!=0)return -1;
    memset(&overlay[slot],0,sizeof(overlay[slot]));strncpy(overlay[slot].name,name,OVERLAY_NAME-1);
    overlay[slot].size=inode.size;overlay[slot].offset=offset;overlay[slot].used=1;return 0;
}
struct list_ctx {yn_rootfs_visit_fn visit;void *context;};
static int ext2_visit(void *opaque,const struct yn_ext2_dirent *entry){
    struct list_ctx *ctx=opaque;return ctx->visit(ctx->context,entry->name,0);
}
int yn_rootfs_list(const char *path,yn_rootfs_visit_fn visit,void *context){
    if(!mounted||!visit)return -1;char full[YN_EXT2_PATH_MAX];if(normalize(path,full,sizeof(full))!=0)return -1;
    struct yn_ext2_inode inode;if(yn_ext2_lookup(&rootfs,full,&inode,NULL)!=0)return -1;
    struct list_ctx ctx={visit,context};int rc=yn_ext2_list_dir(&rootfs,&inode,ext2_visit,&ctx);if(rc<0)return -1;
    if(!strcmp(full,"/exf"))for(unsigned i=0;i<OVERLAY_FILES;i++)if(overlay[i].used)if(visit(context,overlay[i].name,overlay[i].size)!=0)break;
    return 0;
}
const char *yn_rootfs_cwd(void){return cwd;}
int yn_rootfs_chdir(const char *path){
    char full[YN_EXT2_PATH_MAX];if(!mounted||normalize(path,full,sizeof(full))!=0)return -1;
    struct yn_ext2_inode inode;if(yn_ext2_lookup(&rootfs,full,&inode,NULL)!=0||(inode.mode&0xf000u)!=0x4000u)return -1;
    strcpy(cwd,full);return 0;
}
