##### What I'm learning
- Setting up and navigating terminal, doing a full project via terminal as opposed to a standard IDE(feeling like a hackerman)
- I^2C logic, command writing and datasheet handling and the I^2C protocl
    + [ ] Set up I2C theory document, read through the standard and try to get what is going on without claude
- Apparently liquidcrystal I^2C does exactly what I want already, but I want to implement everything myself, this is a _coding adventure_ after all
- Error handling through error codes(and trying(probably failing) to learn NASA-standard code writing)
- General embedded systems engineering things, such as:
    1. Error handling is essential and try-catch doesn't work(generally isn't good practice either)
    2. Avoid allocation to the heap at all costs, so don't use strings(const char* is preferred since it points to alreaady allocated chars)

##### Initial Todo
- [ ] Set up bitbashing alorithm, basic initialisation and setup of screen
- [ ] Clean up bitbash code, deal with error handling in a cleaner way(check claude), not bothered to do this right now
- [ ] Switch to wire library and reimplement all the command wiring functions(probably using a seperate header, keep the original for posterity)
- [ ] Command line setup needs to be able to take parameters in the commands
- [ ] Startup sequence and drawing frames
- [ ] Better command line interface(using the arg and function pointer lookup stuff), also command for reading bytes in and drawing an entire frame to use in the video stuff
- [ ] Write up a cleaner script/format everything for the image processor, and set up a dedicated python video processor