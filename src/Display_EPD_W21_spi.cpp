#include "Display_EPD_W21_spi.h"
#include <SPI.h>

// The SD card is on the same bus and the web server uses it from another task, so every
// byte is sent inside a transaction: that locks the bus until the display is deselected.
static const SPISettings kEpdSpiSettings(4000000, MSBFIRST, SPI_MODE0);

//SPI write byte
void SPI_Write(unsigned char value)
{				   			 
   SPI.transfer(value);
}

//SPI write command
void EPD_W21_WriteCMD(unsigned char command)
{
	SPI.beginTransaction(kEpdSpiSettings);
	EPD_W21_CS_0;
	EPD_W21_DC_0;  // D/C#   0:command  1:data  
	SPI_Write(command);
	EPD_W21_CS_1;
	SPI.endTransaction();
}
//SPI write data
void EPD_W21_WriteDATA(unsigned char datas)
{
	SPI.beginTransaction(kEpdSpiSettings);
	EPD_W21_CS_0;
	EPD_W21_DC_1;  // D/C#   0:command  1:data
	SPI_Write(datas);
	EPD_W21_CS_1;
	SPI.endTransaction();
}
