# Design of Lab 5's Login System

## Mechanisms for Securing

The first security mechanism i implmented was storing hashed passwords in a file instead of plain text passwords. To ensure the passwords couldnt be quickly figured out using something like a rainbow tables technique, I implmented a salt method where i hashed the password together with a "salt" random value> I didnt knwo truly how to generate a random value, but after looking at ed discussion i decided to use uptime, but to ensure users created at similar times didnt have similar salts, i added used sha to hash the uptime with the username of the user which would give unqique salts regardles of how close together users were created. I then sha hashed the salt with the password.

I also wanted to avoid just storing the usernames in plain text, so i used aes encryption where the username would be stored encrypted on the file. The encryption required a key so i hardcoded one in, but since i wanted each username to have its own key to make it more difficult to retreive the usernames, i took the uid of the username sha hashed it with the base key and then used that as the aes key fro encryption. 

## Files Created

userlogin.txt-> stores a list of userEntry structs
usermetadata.txt->stores a singular usermetadatastruct which just holds the uid of the last process created
