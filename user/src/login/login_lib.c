#include "types.h"
#include "user.h"
#include "login.h"
#include "fcntl.h"


static const uchar base_key[AES256_KEY_SIZE_BYTES] = {
  0x7d, 0x3a, 0x91, 0xe4, 0x08, 0xc2, 0x5f, 0xb6,
  0x29, 0x4e, 0xd1, 0x83, 0x6a, 0xf0, 0x17, 0x9c,
  0x54, 0x8b, 0x3e, 0xa7, 0x12, 0xd9, 0x60, 0xef,
  0x45, 0xbc, 0x72, 0x0d, 0x98, 0x6f, 0x24, 0xb1
};

/**
 * Hook into user/src/login/login_init.c in order to intialize any files or
 * data structures necessary for the login system
 * 
 * Called once per boot of xv6
 */
void init_hook() {
  
  int fd2 = open("usermetadata.txt", O_CREATE|O_RDWR);
  login_metadata metadata;
  int status = read_exact(fd2, &metadata, sizeof(metadata));
  if(status <1){
    //file is empty
    metadata.lastUsedUid=-1;
    write_exact(fd2, &metadata, sizeof(metadata));
  }
  close(fd2);
  
  //ensure the userlogin file exists
  int fd = open("userlogin.txt", O_CREATE|O_RDONLY);
  if(fd < 0){
    return ;
  }
  close(fd);

  if(does_user_exist("root")==-1){
    create_user("root", "admin");
  }

  

}

/**
 * Check if user exists in system 
 * 
 * @param username A null-terminated string representing the username
 * @return 0 on success if user exists, -1 for failure otherwise
 */
int does_user_exist(char *username) {
  userEntry temp;
    return get_user(username, &temp);
}
/**
 * Gets the user associated with username, stores it in out pointer, will be null and return -1 if deosnt exist
 */
int get_user(char* username, userEntry *out){
  int fd = open("userlogin.txt", O_RDONLY);
    if(fd < 0){
      return -1;
    }
    int status;
    struct userEntry user;


    while((status=read_full_entry(&user, fd))>0){
      //this wil decrypt username in place
      encrypt_username(user.uid, user.encrypted_username, 1);
      
      //unencrypt the username
      if(strcmp(user.encrypted_username, username)==0){
        *out = user;
        close(fd);
        return 0;
      }
    }
    close(fd);
    return -1;
}
/**
 * Will take the data and perform aes encryption/decryption on it in place
 * @param userid for the username you are encrypting/decrypting
 * @param data the data to be encrypteed/decrypted in palce
 * @return 0 for sucess, -1 for failure
 */
int encrypt_username(int uid, char* data, int should_decrypt){
  if(data==0){
    return -1;
  }
  
  //pad string
  uchar padded[MAX_INPUT_SIZE];
  memset(padded, 0, sizeof(padded));

  //padding based on whether we are encrypting or decrypting
  if(should_decrypt){
    memmove(padded, data, MAX_INPUT_SIZE);
  }
  else{
    int namelen = strlen(data);
    if(namelen>=MAX_INPUT_SIZE){
      return -1;
    }
    memmove(padded, data, namelen);
  }

  


  uchar key[AES256_KEY_SIZE_BYTES];
  aes256_context ctx;
  rfc3686_blk blk;
  getEncryptKey(uid, key);
  aes256_init(&ctx, key);
  memset(&blk, 9, sizeof(rfc3686_blk));
  aes256_setCtrBlk(&ctx, &blk);
  aes256_encrypt_ctr(&ctx, padded, MAX_INPUT_SIZE);
  aes256_done(&ctx);
  memmove(data, padded, MAX_INPUT_SIZE);
  
  //ensure no crucial data gets left over
  memset(padded, 0, sizeof(padded));
  memset(key, 0, sizeof(key));
  return 0;
}

/**
 * Gets the 32 byte KEY user for AES encryption of the usernam; uses base key stored in memory hashed with the uid, ensuring the key is unique per user
 * @param uid userid for who you want to get the key
 * @param outkey where the aes key should be stored
 */
void getEncryptKey(int uid, uchar* out_key){
  sha256_context ctx;
  sha256_init(&ctx);
  sha256_hash(&ctx, &uid, sizeof(uid));
  sha256_hash(&ctx, base_key, sizeof(base_key));
  sha256_done(&ctx,out_key);
}

int encrypt_password(char* password, char* salt, char* hashed_password){
  if(salt == 0||password==0||hashed_password==0){
    return -1;
  }
  int len = strlen(password);
  if(len==0){
    return -1;
  }

  sha256_context ctx;

  sha256_init(&ctx);
  sha256_hash(&ctx, password, len);
  sha256_hash(&ctx, salt, SHA256_SIZE_BYTES);
  sha256_done(&ctx, (uchar*)hashed_password);
  return 0;
}

/**
 * Reads from the userlogin file into userEntry a full struct
 * @param user is where the data should be read into
 * @param fd is the file descriptor opened by the caller to the userlogin file
 * @return 0 for end of file, q for sucess, -1 for truncated entry
 */
int read_full_entry(userEntry *user, int fd){
  return read_exact(fd, user, sizeof(userEntry));
}
/**
 * Why does this helper function not exists already; read
 * @param dst where data is read into
 * @param size size of what we are reading
 * @param fd is the file descriptor 
 * @return 0 for end of file, 1 for sucess, -1 for truncated entry
 */
int read_exact(int fd, void* dst, int size){
  uchar* ptr = (uchar*)dst;
  int total_bytes= 0;
  int bytes_read;
  if(dst ==0||size < 0){
    return -1;
  }
  while(total_bytes < size){
    bytes_read = read(fd, ptr+total_bytes, size-total_bytes);
    if(bytes_read==0 && total_bytes==0){
      //this is end of file
      return 0;
    }
    if(bytes_read<=0){
      return -1;
    }
    total_bytes+=bytes_read;
  }
  return 1;
}/**
 * Why does this helper function not exists already; write loop wrapper
 * @param src where data is read from
 * @param size size of what we are writing
 * @param fd is the file descriptor 
 * @return 0 for end of file, 1 for sucess, -1 for truncated entry
 */
int write_exact(int fd, const void* dst, int size){
  uchar* ptr = (uchar*)dst;
  int total_bytes= 0;
  int bytes_read;
  if(dst ==0||size < 0){
    return -1;
  }
  while(total_bytes < size){
    bytes_read = write(fd, ptr+total_bytes, size-total_bytes);
    
    if(bytes_read<=0){
      return -1;
    }
    total_bytes+=bytes_read;
  }
  return 1;
}

/**
 * Create a user in the system associated with the username and password. Cannot
 * overwrite an existing username with a new password. Expectation is for
 * created users to have a unique non-root uid.
 * 
 * @param username A null-terminated string representing the username
 * @param password A null-terminated string representing the password
 * @return 0 on success, -1 for failure
 */
int create_user(char *username, char *password) {
  if(password==0||username==0||strlen(password)>=MAX_INPUT_SIZE ||strlen(username)>=MAX_INPUT_SIZE||does_user_exist(username)==0){
    return -1;
  }
  //otherwise write user entry
  userEntry user;
  
  //get salt
  get_salt(user.salt, username);

  if(encrypt_password(password, user.salt, user.password_hash)<0){
    return -1;
  }
  //get user id
  user.uid = get_next_uid();
  //encrypt username
  strcpy(user.encrypted_username, username);
  if (encrypt_username(user.uid, user.encrypted_username, 0)<0){
    return -1;
  };
  



  int fd = open("userlogin.txt", O_RDWR);
  //get to end of file
  if(get_to_end(fd)<0){
    return -1;
  };
  if(write_exact(fd, &user, sizeof(user))<1){
    return -1;
  }
  close(fd);
  return 0;
}

int get_next_uid(){
  int fd = open("usermetadata.txt", O_RDWR);
  if(fd < 0){
    return -1;
  }
  int uid;
  login_metadata meta;
  if(read_exact(fd, &meta, sizeof(login_metadata))<1){
    return -1;
  }
  close(fd);

  meta.lastUsedUid+=1;
  uid = meta.lastUsedUid;
  fd = open("usermetadata.txt", O_RDWR);
  if(fd < 0){
    return -1;
  }
  if(write_exact(fd, &meta, sizeof(login_metadata))<1){
    return -1;
  };
  close(fd);
  return uid;
}
//mixing uptime with username and hashing it to make salt a bit more random
void get_salt(char* salt_dst, char* username){

  int up = uptime();

  sha256_context ctx;
  sha256_init(&ctx);
  sha256_hash(&ctx, &up, sizeof(up));
  sha256_hash(&ctx, username, strlen(username));
  sha256_done(&ctx, (uchar*)salt_dst);


}

/**
 * Login a user in the system associated with the username and password. Launch
 * the shell under the right permissions for the user. If no such user exists
 * or the password is incorrect, then login will fail.
 * 
 * @param username A null-terminated string representing the username
 * @param password A null-terminated string representing the password
 * @return no return on success, -1 for failure
 */
int login_user(char *username, char *password) {
  userEntry user;
  if(get_user(username, &user)<0){
    return -1;
  }
  //authenticate password
  char hashed_guess[SHA256_SIZE_BYTES];
  if(encrypt_password(password, user.salt, hashed_guess)<0){
    return -1;
  }
  if(sha256_equal((uchar*)hashed_guess, (uchar*)user.password_hash)==0){
    char *argv[] = { "sh", 0 };
    if(setuid(user.uid)<0){
      return -1;
    }
    exec("sh", argv);

  }
  return -1;
}
/* compares two sha256 hashes 0 if they are equal -1 if not*/
int sha256_equal(const uchar *a, const uchar *b) {
  if (a == 0 || b == 0) {
    return -1;
  }

  uchar diff = 0;
  for (int i = 0; i < SHA256_SIZE_BYTES; i++) {
    diff |= a[i] ^ b[i];
  }
return diff == 0 ? 0 : -1;
}
int get_to_end(int fd) {
  char buf[512];
  int n;
  while ((n = read(fd, buf, sizeof(buf))) > 0) {
  }
  //erase any memory read
  memset(buf, 0, sizeof(buf));
  return (n == 0) ? 0 : -1;
}