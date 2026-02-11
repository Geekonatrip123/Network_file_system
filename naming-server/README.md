# To Do list
- [x] client ack when request is received
- [x] return ip and port when client requests read/write
- [x] handle read/write (have locks etc)
    - [x] for write, do on all backups asynchronously
- [ ] handle creation, deletion, copy requests (comm with ss, then send back to client)
    - [ ] for copy read from ss1 -> write to ss2 (find ss1, ss2 from get file thing) call read/write (implement them first)
- [ ] handle listing requests (send direct)
- [ ]  multiple clients (add to do)
- [ ] detect ss faults (ping every x seconds and check ack??)
- [ ] if ss > 2, do backup thing (later)
- [ ] recovery check if ss already exists and then update backups
- [ ] logging in nm every request create common funcs for printing etc.

## VSH Immediate To Do
- [ ] 2 ports for storage server, one for keeping track
- [ ] storage server add all paths
