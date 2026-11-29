#ifndef INCLUDE_LOGIN_h_
#define INCLUDE_LOGIN_h_
#include "crypto.h"
#include "crypto/sha256.h"
#include "crypto/aes256.h"

#define MAX_INPUT_SIZE (100)
typedef struct userEntry{
  ushort uid;
  char salt[SHA256_SIZE_BYTES];
  char password_hash[SHA256_SIZE_BYTES];
  char encrypted_username[MAX_INPUT_SIZE];
} userEntry;
typedef struct login_metadata{
  int lastUsedUid;
} login_metadata;



int get_next_uid();
int get_user(char* username, userEntry *out);
int encrypt_username(int uid, char* data, int should_decrypt);
void getEncryptKey(int uid, uchar* out_key);
int encrypt_password(char* password, char* salt, char* hashed_password);
int read_full_entry(userEntry *user, int fd);
int read_exact(int fd, void* dst, int size);
int write_exact(int fd, const void* dst, int size);
void get_salt(char* salt_dst, char* username);
int sha256_equal(const uchar *a, const uchar *b);
int get_to_end(int fd);






/**
 * Hook into user/src/login/login_init.c in order to intialize any files or
 * data structures necessary for the login system
 * 
 * Called once per boot of xv6
 */
void init_hook();

/**
 * Check if user exists in system 
 * 
 * @param username A null-terminated string representing the username
 * @return 0 on success if user exists, -1 for failure otherwise
 */
int does_user_exist(char *username);

/**
 * Create a user in the system associated with the username and password. Cannot
 * overwrite an existing username with a new password. Expectation is for
 * created users to have a unique non-root uid.
 * 
 * @param username A null-terminated string representing the username
 * @param password A null-terminated string representing the password
 * @return 0 on success, -1 for failure
 */
int create_user(char *username, char *password);

/**
 * Login a user in the system associated with the username and password. Launch
 * the shell under the right permissions for the user. If no such user exists
 * or the password is incorrect, then login will fail.
 * 
 * @param username A null-terminated string representing the username
 * @param password A null-terminated string representing the password
 * @return no return on success, -1 for failure
 */
int login_user(char *username, char *password);

#endif // INCLUDE_LOGIN_h_
