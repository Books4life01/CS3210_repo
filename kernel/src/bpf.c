#include "asm/x86.h"
#include "types.h"
#include "defs.h"
#include "memlayout.h"
#include "param.h"
#include "mmu.h"
#include "proc.h"
#include "bpf.h"

//Initializes the BPF VM.
struct bpf_vm vm;
struct spinlock vm_lock;
void bpf_init(void){
    vm.ip=0;
    for(int i = 0; i < NUM_HOOKS; i++){
        vm.loaded[i]=0;
        vm.insn_cnt[i]=0;
    }
    for(int i = 0; i < MAPSIZE; i++){
        vm.map[i]=0;
    }
    initlock(&vm_lock, "bpf");

    return;
}
//Loads a BPF program into the VM.

int bpf_load(const union bpf_attr *attr){
    acquire(&vm_lock);
    if(!attr || !attr->prog.insns || attr->prog.insn_cnt == 0 || attr->prog.insn_cnt>NUMINSNS || attr->prog.hook >= NUM_HOOKS) {// check attr
        release(&vm_lock);
        return -1;
    }
    uint bytes = attr->prog.insn_cnt*sizeof(struct bpf_insn);
    //check to ensure program is in its own adress space
    if((uint)attr->prog.insns >= myproc()->sz || bytes > myproc()->sz - (uint)attr->prog.insns){
        release(&vm_lock);
        return -1;
    }
    vm.insn_cnt[attr->prog.hook] = attr->prog.insn_cnt;
    memmove(vm.insns[attr->prog.hook], attr->prog.insns, sizeof(struct bpf_insn)*attr->prog.insn_cnt);
    vm.ip=0;
    vm.loaded[attr->prog.hook]=1;
    release(&vm_lock);
    return 0;
}
//Runs the BPF program.

int bpf_run(int hook){
    acquire(&vm_lock);
    if(hook>=NUM_HOOKS || hook < 0){
        release(&vm_lock);
        return -1;
    }

    if(!vm.loaded[hook]){
            release(&vm_lock);
            return 0;
        }

    

    //zero memor bc its suppsoed to be rset?
    memset(vm.mem, 0, sizeof(vm.mem));
    //load the packet into memory at adress 0
    vm.mem[0]=myproc()->uid;

    //zero registers, prob not needed 
    memset(vm.reg, 0, sizeof(vm.reg));

    //reset ip
    vm.ip=0;

    //loop through the instructions
    struct bpf_insn cur_isn;

    while(vm.ip<vm.insn_cnt[hook]){
        cur_isn = vm.insns[hook][vm.ip];
        vm.ip++;   

        switch (cur_isn.opcode){
            case LD_OPCODE:
                vm.reg[cur_isn.dst_reg] = vm.mem[cur_isn.src_addr];
                break;
            case LDI_OPCODE:
                vm.reg[cur_isn.dst_reg] = cur_isn.imm;
                break;
            case JE_OPCODE:
                if(vm.reg[cur_isn.reg0]==vm.reg[cur_isn.reg1]){
                    vm.ip +=cur_isn.offset;
                }
                break;
            case JGT_OPCODE:
                if(vm.reg[cur_isn.reg0]>vm.reg[cur_isn.reg1]){
                    vm.ip +=cur_isn.offset;
                }
                break;
            case JGE_OPCODE:
                if(vm.reg[cur_isn.reg0]>=vm.reg[cur_isn.reg1]){
                    vm.ip +=cur_isn.offset;
                }
                break;
            case ADD_OPCODE:
                vm.reg[cur_isn.dst_reg]+=vm.reg[cur_isn.reg0];
                break;
            case SUB_OPCODE:
                vm.reg[cur_isn.dst_reg]-=vm.reg[cur_isn.reg0];
                break;
            case CALL_OPCODE:
                if(cur_isn.imm==BPF_FUNC_map_lookup_elem){
                    vm.reg[0]=vm.map[vm.reg[0]];
                }
                else if(cur_isn.imm==BPF_FUNC_map_update_elem){
                    vm.map[vm.reg[0]]=vm.reg[1];
                }
                break;
            case RET_DROP_OPCODE:
                release(&vm_lock);
                return -1;
            case RET_PASS_OPCODE:
                release(&vm_lock);
                return 0;
            default:
                break;
        }
    }
    release(&vm_lock);
    return 0;
}

int sys_bpf(){
    int cmd; 
    union bpf_attr *attr;
    if(argint(0,&cmd)<0){
        return -1;
    }
    if(
        argptr(
            1, 
            (char**)&attr, 
            sizeof(*attr))<0 
    ) {
        return -1;
    }
    if(cmd==0){
        if(!attr || !attr->prog.insns || attr->prog.insn_cnt == 0 || attr->prog.insn_cnt>NUMINSNS){
            return -1; 
        }
        
        return bpf_load(attr);
    }
    else if(cmd ==1){
        acquire(&vm_lock);
        if(attr->map.index < 0 || attr->map.index > 15){
            release(&vm_lock);
            return -1;
        }
        attr->map.value = vm.map[attr->map.index];
        release(&vm_lock);
        return 0;
    }
    else if(cmd==2){
        acquire(&vm_lock);
        if(attr->map.index < 0 || attr->map.index > 15){
            release(&vm_lock);
            return -1;
        }
        vm.map[attr->map.index]=attr->map.value;
        release(&vm_lock);
        return 0;
    }
    else return -1;
}
