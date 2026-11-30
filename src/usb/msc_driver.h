#ifndef MSC_DRIVER_H_
#define MSC_DRIVER_H_

// Mount newly attached USB drives as FatFs drives "0:".."3:" (and list their
// files), unmount removed ones. Call from the main loop after tuh_task(),
// never from a TinyUSB callback: FatFs calls tuh_task() while it waits for
// the drive.
void msc_task(void);

#endif
