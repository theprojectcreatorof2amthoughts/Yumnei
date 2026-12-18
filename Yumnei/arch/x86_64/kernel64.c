#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include "../../kernel/drivers/console.h"
#include "rootfs64.h"
#include "user_exec64.h"
#include "../../kernel/user/yex.h"

#define MB2_BOOT_MAGIC 0x36d76289u
#define MB2_TAG_END 0u
#define MB2_TAG_MMAP 6u
#define MB2_MAX_INFO_SIZE (1024u * 1024u)
#define BOOTSTRAP_IDENTITY_LIMIT (1ull << 30)
#define YEX_FILE_MAX (1024u * 1024u + 80u)
#define SHELL_LINE_MAX 160u
#define SHELL_ARGS 4u

struct mb2_info_header { uint32_t total_size; uint32_t reserved; };
struct mb2_tag { uint32_t type; uint32_t size; };
struct mb2_mmap_tag { uint32_t type,size,entry_size,entry_version; };
struct mb2_mmap_entry { uint64_t base,length; uint32_t type,reserved; } __attribute__((packed));

static inline void outb(uint16_t port,uint8_t value){__asm__ volatile("outb %0,%1"::"a"(value),"Nd"(port));}
static inline uint8_t inb(uint16_t port){uint8_t value;__asm__ volatile("inb %1,%0":"=a"(value):"Nd"(port));return value;}

void yn_console_write(const char *data,size_t length){if(!data)return;for(size_t i=0;i<length;i++)console_write_char(data[i]);}
#define PS2_DATA 0x60u
#define PS2_STATUS 0x64u
#define COM1_DATA 0x3F8u
#define COM1_STATUS 0x3FDu
static bool keyboard_shift,keyboard_caps,keyboard_extended;
static const char keyboard_map[128] = {
    [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',
    [0x07]='6',[0x08]='7',[0x09]='8',[0x0A]='9',[0x0B]='0',
    [0x0C]='-',[0x0D]='=',[0x0E]='\b',[0x0F]='\t',
    [0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',[0x14]='t',
    [0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',
    [0x1A]='[',[0x1B]=']',[0x1C]='\n',
    [0x1E]='a',[0x1F]='s',[0x20]='d',[0x21]='f',[0x22]='g',
    [0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',[0x27]=';',
    [0x28]='\'',[0x29]=0x60,[0x2B]='\\',
    [0x2C]='z',[0x2D]='x',[0x2E]='c',[0x2F]='v',[0x30]='b',
    [0x31]='n',[0x32]='m',[0x33]=',',[0x34]='.',[0x35]='/',
    [0x39]=' '
};
static const char keyboard_shift_map[128] = {
    [0x02]='!',[0x03]='@',[0x04]='#',[0x05]='$',[0x06]='%',
    [0x07]='^',[0x08]='&',[0x09]='*',[0x0A]='(',[0x0B]=')',
    [0x0C]='_',[0x0D]='+',[0x1A]='{',[0x1B]='}',[0x27]=':',
    [0x28]='"',[0x29]='~',[0x2B]='|',[0x33]='<',[0x34]='>',
    [0x35]='?'
};
static int keyboard_translate(uint8_t code)
{
    if (code == 0xE0u || code == 0xE1u) {
        keyboard_extended = true;
        return -1;
    }
    if (keyboard_extended) {
        keyboard_extended = false;
        return -1;
    }
    if (code == 0x2Au || code == 0x36u) { keyboard_shift = true; return -1; }
    if (code == 0xAAu || code == 0xB6u) { keyboard_shift = false; return -1; }
    if (code == 0x3Au) { keyboard_caps = !keyboard_caps; return -1; }
    if (code & 0x80u) return -1;

    char c = keyboard_map[code];
    if (c >= 'a' && c <= 'z') {
        if (keyboard_shift != keyboard_caps)
            c = (char)(c - ('a' - 'A'));
    } else if (keyboard_shift && keyboard_shift_map[code]) {
        c = keyboard_shift_map[code];
    }
    return c ? (unsigned char)c : -1;
}
static bool keyboard_wait_input_empty(void){for(uint32_t i=0;i<100000u;i++){if((inb(PS2_STATUS)&2u)==0)return true;__asm__ volatile("pause");}return false;}
static void keyboard_init(void){
keyboard_shift=false;keyboard_caps=false;keyboard_extended=false;
for(uint32_t i=0;i<32u&&(inb(PS2_STATUS)&1u);i++)(void)inb(PS2_DATA);
if(!keyboard_wait_input_empty())return;
outb(PS2_STATUS,0x20u);uint32_t timeout=100000u;
while(timeout--&&!(inb(PS2_STATUS)&1u))__asm__ volatile("pause");
if(!(inb(PS2_STATUS)&1u))return;
uint8_t config=inb(PS2_DATA);config=(uint8_t)(config& (uint8_t)~0x11u);
if(!keyboard_wait_input_empty())return;outb(PS2_STATUS,0x60u);
if(!keyboard_wait_input_empty())return;outb(PS2_DATA,config);
if(!keyboard_wait_input_empty())return;outb(PS2_STATUS,0xAEu);(void)keyboard_wait_input_empty();
}
static char keyboard_read_char(void)
{
    for (;;) {
        uint8_t status = inb(PS2_STATUS);
        if (status & 0x01u) {
            uint8_t code = inb(PS2_DATA);
            if ((status & 0x20u) == 0) {
                int c = keyboard_translate(code);
                if (c >= 0) return (char)c;
            }
        }
        if (inb(COM1_STATUS) & 0x01u)
            return (char)inb(COM1_DATA);
        __asm__ volatile("pause");
    }
}
static int string_equal_ci(const char *a,const char *b)
{
    while (*a && *b) {
        char x=*a++, y=*b++;
        if (x>='A'&&x<='Z') x=(char)(x+('a'-'A'));
        if (y>='A'&&y<='Z') y=(char)(y+('a'-'A'));
        if (x!=y) return 1;
    }
    return *a==*b ? 0 : 1;
}
static uint32_t read_le32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static uint64_t read_le64(const uint8_t *p){
    return (uint64_t)read_le32(p)|((uint64_t)read_le32(p+4u)<<32);
}
static void console_u32(uint32_t value){
    char digits[10];uint32_t count=0;
    if(!value){console_write_char('0');return;}
    while(value&&count<sizeof(digits)){digits[count++]=(char)('0'+value%10u);value/=10u;}
    while(count)console_write_char(digits[--count]);
}
static const char *memory_type_name(uint32_t type){
    switch(type){case 1:return "available";case 2:return "reserved";case 3:return "ACPI-reclaimable";case 4:return "ACPI-NVS";case 5:return "bad";default:return "unknown";}
}
static int parse_multiboot2_memory_map(uint32_t address){
    console_write("MMAP: A entry\n");
    if(!address||(address&7u)||(uint64_t)address+sizeof(struct mb2_info_header)>BOOTSTRAP_IDENTITY_LIMIT){
        console_write("Yumnei: invalid Multiboot2 information address.\n");return -1;
    }
    console_write("MMAP: B info pointer accepted\n");
    const struct mb2_info_header *info=(const struct mb2_info_header *)(uintptr_t)address;
    uint32_t total=info->total_size;
    console_write("MMAP: C header read\n");
    if(total<16u||total>MB2_MAX_INFO_SIZE||(uint64_t)address+total>BOOTSTRAP_IDENTITY_LIMIT){
        console_write("Yumnei: invalid Multiboot2 information size.\n");return -1;
    }
    const uint8_t *bytes=(const uint8_t *)(uintptr_t)address;
    uint32_t offset=8,usable=0,regions=0;int found_map=0,found_end=0;
    while(offset<=total-8u){
        console_write("MMAP: D tag pointer\n");
        const struct mb2_tag *tag=(const struct mb2_tag *)(bytes+offset);
        uint32_t tag_type=tag->type;
        uint32_t tag_size=tag->size;
        console_write("MMAP: E tag header read\n");
        if(tag_size<8u||tag_size>total-offset){console_write("MMAP: invalid tag bounds\n");return -1;}
        if(tag_type==MB2_TAG_END){if(tag_size!=8u)return -1;found_end=1;break;}
        if(tag_type==MB2_TAG_MMAP){
            console_write("MMAP: F mmap tag found\n");
            const uint8_t *map_bytes=bytes+offset;
            uint32_t map_size=read_le32(map_bytes+4u);
            uint32_t entry_size=read_le32(map_bytes+8u);
            console_write("MMAP: G mmap header read\n");
            if(map_size<16u||entry_size<sizeof(struct mb2_mmap_entry)||(map_size-16u)%entry_size)return -1;
            found_map=1;uint32_t count=(map_size-16u)/entry_size;
            const uint8_t *entries=map_bytes+16u;
            for(uint32_t i=0;i<count;i++){
                console_write("MMAP: H entry pointer\n");
                const uint8_t *raw=entries+(size_t)i*entry_size;
                uint64_t base=read_le64(raw);
                uint64_t length=read_le64(raw+8u);
                uint32_t type=read_le32(raw+16u);
                console_write("MMAP: I entry fields read\n");
                console_write("  mmap region ");console_u32(regions);
                console_write(": type=");console_write(memory_type_name(type));
                console_write(", base-low=");console_u32((uint32_t)base);
                console_write(", length-low=");console_u32((uint32_t)length);
                console_write("\n");
                regions++;if(type==1u)usable++;
            }
        }
        uint32_t aligned=(tag_size+7u)&~7u;
        if(aligned<tag_size||aligned>total-offset)return -1;
        offset+=aligned;
    }
    if(!found_end||!found_map)return -1;
    console_write("Yumnei: validated memory map; regions=");console_u32(regions);
    console_write(", usable=");console_u32(usable);console_write(".\n");
    return 0;
}

static uint8_t yex_file[YEX_FILE_MAX] __attribute__((aligned(16)));
static int list_entry(void *context,const char *name,uint32_t size){
    (void)context;console_write("  ");console_write(name);
    if(size){console_write("  (");console_u32(size);console_write(" bytes)");}
    console_write("\n");
    return 0;
}
static int has_suffix(const char *name,const char *suffix){
    size_t a=strlen(name),b=strlen(suffix);if(a<b)return 0;
    name+=a-b;for(size_t i=0;i<b;i++){char x=name[i],y=suffix[i];if(x>='A'&&x<='Z')x=(char)(x+32);if(y>='A'&&y<='Z')y=(char)(y+32);if(x!=y)return 0;}return 1;
}
static int safe_executable_name(const char *name){
    if(!name||!*name||strlen(name)>96u)return 0;
    for(const char *p=name;*p;p++)if(*p=='/'||*p=='\\'||*p==':'||*p==' '||*p=='\t')return 0;
    return 1;
}
static int tokenize(char *line,char **argv){
    int argc=0;char *p=line;
    while(*p&&argc<(int)SHELL_ARGS){while(*p==' '||*p=='\t')*p++=0;if(!*p)break;argv[argc++]=p;while(*p&&*p!=' '&&*p!='\t')p++;if(*p)*p++=0;}
    return argc;
}
static void shell_help(void){
    console_write("Commands:\n");
    console_write("  ls [path]             list a directory\n");
    console_write("  cd <path>             change directory\n");
    console_write("  pwd                   print current directory\n");
    console_write("  cfl <file> /exf       copy a file into /exf (RAM overlay)\n");
    console_write("  cmdchk <name>         execute /exf/<name>.yex\n");
    console_write("  cat <file>            print a text file\n");
    console_write("  lsf <file>            print a file with line numbers\n");
    console_write("  ./<program>           execute an installed YEX program\n");
    console_write("  whoami, uname         show session and system identity\n");
    console_write("  echo                  print text\n");
    console_write("  clear                 clear the screen\n");
    console_write("  help                  show this help\n");
    console_write("  exit                  keep the system shell running\n");
}
static void shell_list(const char *path){
    if(yn_rootfs_list(path,list_entry,NULL)!=0)console_write("ls: cannot read directory\n");
}
static void shell_copy(const char *source,const char *destination){
    if(strcmp(destination,"/exf")!=0){console_write("cfl: destination must be /exf\n");return;}
    if(yn_rootfs_copy_to_exf(source,destination)!=0)console_write("cfl: copy failed (source missing, too large, or /exf overlay full)\n");
    else {console_write("cfl: copied ");console_write(source);console_write(" -> /exf\n");}
}
static void shell_execute(const char *argument){
    int local=!strncmp(argument,"./",2);
    if(local)argument+=2;
    if(!safe_executable_name(argument)){console_write("execute: use a simple program name\n");return;}
    char filename[112],path[128];
    size_t length=strlen(argument);
    if(has_suffix(argument,".yex"))strcpy(filename,argument);
    else {if(length+5>=sizeof(filename)){console_write("execute: name too long\n");return;}strcpy(filename,argument);strcat(filename,".yex");}
    if(local)strcpy(path,filename);
    else {strcpy(path,"/exf/");strcat(path,filename);}
    size_t size=0;
    if(yn_rootfs_read(path,yex_file,sizeof(yex_file),&size)!=0){console_write("cmdchk: executable not found: ");console_write(path);console_write("\n");return;}
    struct yn_yex_image image;
    if(yn_yex_validate(yex_file,size,&image)!=0){console_write("cmdchk: invalid or unsupported YEX v1 executable\n");return;}
    console_write(path);console_write("\n");
    int status=yn_yex_execute(yex_file,size);
    console_write("cmdchk: process exited with status ");console_u32((uint32_t)status);console_write("\n");
}
static const char *shell_resolve_home(const char *input,char *output,size_t capacity){
    static const char home[]="/home/root";
    if(strcmp(input,"-|")==0){
        if(capacity<sizeof(home))return NULL;
        memcpy(output,home,sizeof(home));return output;
    }
    if(strncmp(input,"-|/",3)==0){
        size_t a=sizeof(home)-1u,b=strlen(input+3);
        if(a+b+2u>capacity)return NULL;
        memcpy(output,home,a);output[a]='/';memcpy(output+a+1u,input+3,b+1u);
        return output;
    }
    return input;
}
static void shell_cat(const char *path){
    size_t size=0;if(yn_rootfs_read(path,yex_file,sizeof(yex_file),&size)!=0){console_write("cat: file not found or too large\n");return;}
    yn_console_write((const char *)yex_file,size);if(!size||yex_file[size-1]!='\n')console_write("\n");
}
static void shell_list_file(const char *path){
    size_t size=0;
    if(yn_rootfs_read(path,yex_file,sizeof(yex_file),&size)!=0){
        console_write("lsf: file not found or too large\n");return;
    }
    uint32_t line_number=1;
    size_t start=0;
    for(size_t i=0;i<=size;i++){
        if(i==size||yex_file[i]=='\n'){
            console_u32(line_number++);console_write("  ");
            if(i>start)yn_console_write((const char *)yex_file+start,i-start);
            console_write("\n");start=i+1;
        }
    }
}
static void shell_echo(char **argv,int argc){
    for(int i=1;i<argc;i++){if(i>1)console_write_char(' ');console_write(argv[i]);}
    console_write("\n");
}
static void shell_loop(void){
    char line[SHELL_LINE_MAX];char *argv[SHELL_ARGS];char expanded_path[SHELL_LINE_MAX];
    console_write("\nYumnei V2.1\nDistributed by YNU Systems\n");
    console_write("Native x86-64 shell. Type help.\n");
    for(;;){
        console_write("root$user: ");size_t pos=0;
        for(;;){char ch=keyboard_read_char();
            if(ch=='\r'||ch=='\n'){console_write("\n");line[pos]=0;break;}
            if(ch=='\b'||(uint8_t)ch==0x7f){if(pos){pos--;console_write("\b \b");}continue;}
            if((uint8_t)ch>=32u&&pos<SHELL_LINE_MAX-1u){line[pos++]=ch;console_write_char(ch);}
        }
        int argc=tokenize(line,argv);if(!argc)continue;
        if(!string_equal_ci(argv[0],"help"))shell_help();
        else if(!strcmp(argv[0],"ls")){const char *p=argc>1?shell_resolve_home(argv[1],expanded_path,sizeof(expanded_path)):yn_rootfs_cwd();if(p)shell_list(p);else console_write("ls: path too long\n");}
        else if(!strcmp(argv[0],"lsf")){const char *p=argc==2?shell_resolve_home(argv[1],expanded_path,sizeof(expanded_path)):NULL;if(!p)console_write("Usage: lsf <file>\n");else shell_list_file(p);}
        else if(!strcmp(argv[0],"whoami"))console_write("root\n");
        else if(!strcmp(argv[0],"uname"))console_write("Yumnei 2.1 x86_64\n");
        else if(!strcmp(argv[0],"echo"))shell_echo(argv,argc);
        else if(!strncmp(argv[0],"./",2))shell_execute(argv[0]);
        else if(!strcmp(argv[0],"pwd")){console_write(yn_rootfs_cwd());console_write("\n");}
        else if(!strcmp(argv[0],"cd")){const char *p=argc==2?shell_resolve_home(argv[1],expanded_path,sizeof(expanded_path)):NULL;if(!p||yn_rootfs_chdir(p)!=0)console_write("cd: directory not found\n");}
        else if(!strcmp(argv[0],"cfl")){if(argc!=3)console_write("Usage: cfl <file> /exf\n");else shell_copy(argv[1],argv[2]);}
        else if(!strcmp(argv[0],"cmdchk")){if(argc!=2)console_write("Usage: cmdchk <name>\n");else shell_execute(argv[1]);}
        else if(!strcmp(argv[0],"cat")){const char *p=argc==2?shell_resolve_home(argv[1],expanded_path,sizeof(expanded_path)):NULL;if(!p)console_write("Usage: cat <file>\n");else shell_cat(p);}
        else if(!strcmp(argv[0],"clear"))console_clear();
        else if(!strcmp(argv[0],"exit"))console_write("The system shell cannot be exited.\n");
        else {console_write("Unknown command: ");console_write(argv[0]);console_write("\n");}
    }
}

void kernel64_main(uint32_t multiboot_magic,uint32_t multiboot_info){
    console_init();keyboard_init();console_write("\nYumnei V2.1\nDistributed by YNU Systems\n");
    console_write("Yumnei: entered x86-64 long mode.\n");
    if(multiboot_magic!=MB2_BOOT_MAGIC){console_write("Yumnei: fatal: invalid Multiboot2 boot magic.\n");for(;;)__asm__ volatile("cli; hlt");}
    console_write("Yumnei: Multiboot2 handoff verified.\n");
    if(parse_multiboot2_memory_map(multiboot_info)!=0){console_write("Yumnei: unsafe boot memory map.\n");for(;;)__asm__ volatile("cli; hlt");}
    console_write("Yumnei: probing primary-master disk and mounting ext2 root...\n");
    if(yn_rootfs_init()!=0){console_write("Yumnei: fatal: cannot mount ext2 root filesystem. Attach a Yumnei disk image.\n");for(;;)__asm__ volatile("cli; hlt");}
    console_write("Yumnei: mounted ext2 root; /exf and /home/root available.\n");
    if(yn_user_init()!=0){console_write("Yumnei: fatal: cannot initialize user-mode execution.\n");for(;;)__asm__ volatile("cli; hlt");}
    console_write("Yumnei: YEX v1 x86-64 user execution enabled.\n");
    shell_loop();
    for(;;)__asm__ volatile("cli; hlt");
}
