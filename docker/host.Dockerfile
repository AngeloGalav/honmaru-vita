# The PC's side: the packer, the tests, and a 32-bit ARM Linux to run the game's code on the Vita's kind of processor.
FROM ubuntu:24.04
COPY host-packages.txt host-setup.sh /tmp/
RUN sh /tmp/host-setup.sh /tmp/host-packages.txt
