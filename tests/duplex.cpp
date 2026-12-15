/******************************************/
/*
  duplex.cpp
  by Gary P. Scavone, 2006-2019.

  This program opens a duplex stream and passes
  input directly through to the output.
*/
/******************************************/

#include "RtAudio.h"
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <cstdio>

/*
typedef char MY_TYPE;
#define FORMAT RTAUDIO_SINT8


typedef signed short MY_TYPE;
#define FORMAT RTAUDIO_SINT16


typedef S24 MY_TYPE;
#define FORMAT RTAUDIO_SINT24

typedef signed long MY_TYPE;
#define FORMAT RTAUDIO_SINT32

typedef float MY_TYPE;
#define FORMAT RTAUDIO_FLOAT32
*/
typedef double MY_TYPE;
#define FORMAT RTAUDIO_FLOAT64

struct userData // struct de la q3c
  {
  // unsigned int bufferBytes; //avec micro
  unsigned int channels; //avec fichier
  MY_TYPE *samples;       // whole audio file in memory
  size_t NSamplesInFile;             // total number of samples in the file
  size_t positionInFile;               // index of the next sample to send
  };

void usage( void ) {
  // Error function in case of incorrect command-line
  // argument specifications
  std::cout << "\nuseage: duplex N fs <iDevice> <oDevice> <iChannelOffset> <oChannelOffset>\n";
  std::cout << "    where N = number of channels,\n";
  std::cout << "    fs = the sample rate,\n";
  std::cout << "    iDevice = optional input device index to use (default = 0),\n";
  std::cout << "    oDevice = optional output device index to use (default = 0),\n";
  std::cout << "    iChannelOffset = an optional input channel offset (default = 0),\n";
  std::cout << "    and oChannelOffset = optional output channel offset (default = 0).\n\n";
  exit( 0 );
}

unsigned int getDeviceIndex( std::vector<std::string> deviceNames, bool isInput = false )
{
  unsigned int i;
  std::string keyHit;
  std::cout << '\n';
  for ( i=0; i<deviceNames.size(); i++ )
    std::cout << "  Device #" << i << ": " << deviceNames[i] << '\n';
  do {
    if ( isInput )
      std::cout << "\nChoose an input device #: ";
    else
      std::cout << "\nChoose an output device #: ";
    std::cin >> i;
  } while ( i >= deviceNames.size() );
  std::getline( std::cin, keyHit );  // used to clear out stdin
  return i;
}

double streamTimePrintIncrement = 1.0; // seconds
double streamTimePrintTime = 1.0; // seconds

int inout( void *outputBuffer, void* /*inputBuffer*/, unsigned int nBufferFrames,
           double streamTime, RtAudioStreamStatus status, void *data )
{
  // Since the number of input and output channels is equal, we can do
  // a simple buffer copy operation here.
  if ( status ) std::cout << "Stream over/underflow detected." << std::endl;

  if ( streamTime >= streamTimePrintTime ) {
    std::cout << "streamTime = " << streamTime << std::endl;
    streamTimePrintTime += streamTimePrintIncrement;
  }
  
  // utilisation micro
  // userData *userdata = (userData *) data;
  // size_t nbElements = userdata->bufferBytes / sizeof(MY_TYPE);
  // MY_TYPE *in = (MY_TYPE *) inputBuffer;
  // MY_TYPE *out = (MY_TYPE *) outputBuffer;
  // for (size_t i = 0; i < nbElements; i++) {
  //   out[i] = in[i];
  // }

  userData *userdata = (userData *) data;
  MY_TYPE *out = (MY_TYPE *) outputBuffer;

  // size_t N = userdata->bufferBytes / sizeof(MY_TYPE);   // = nBufferFrames * channels avec micro
  size_t N = (size_t) nBufferFrames * userdata->channels; //ave cfichier

  size_t remaining = userdata->NSamplesInFile - userdata->positionInFile;
  size_t nCopy = (remaining < N) ? remaining : N;

  for ( size_t i = 0; i < nCopy; i++ )
    out[i] = userdata->samples[userdata->positionInFile + i];

  for ( size_t i = nCopy; i < N; i++ )
    out[i] = 0.0;

  userdata->positionInFile += nCopy;
  return 0;
}

int main( int argc, char *argv[] )
{
  printf("taille MY_TYPE  %ld\n", sizeof(MY_TYPE));
  FILE *fichier_a_lire = fopen("/home/lilian/Documents/sicom3A/real_time_processing/BE_tstr_2026_v1(1)/BE_tstr_2026_v1/audio_files/F01_a3_s100_v04.bin", "rb");
  printf("adresse fichier %p \n", (void *)fichier_a_lire);
  fseek(fichier_a_lire, 0L, SEEK_END);
  long taille_fichier = ftell(fichier_a_lire);
  fseek(fichier_a_lire, 0L, SEEK_SET);
  printf("Taille du fichier octets: %ld \n", taille_fichier);
  size_t nb_echantillons_fichier = taille_fichier / sizeof(MY_TYPE);
  printf("Taille du fichier echantillons: %ld \n", nb_echantillons_fichier);
  unsigned int channels, fs, oDevice = 0, iDevice = 0, iOffset = 0, oOffset = 0;
  
  std::vector<MY_TYPE> fileSamples( nb_echantillons_fichier );
  size_t nRead = fread( fileSamples.data(), sizeof(MY_TYPE), nb_echantillons_fichier, fichier_a_lire );
  fclose( fichier_a_lire );
  printf("Echantillons lus : %zu / %zu\n", nRead, nb_echantillons_fichier);
  
  // Minimal command-line checking
  if (argc < 3 || argc > 7 ) usage();

  RtAudio adac;
  std::vector<unsigned int> deviceIds = adac.getDeviceIds();
  if ( deviceIds.size() < 1 ) {
    std::cout << "\nNo audio devices found!\n";
    exit( 1 );
  }

  channels = (unsigned int) atoi(argv[1]);
  fs = (unsigned int) atoi(argv[2]);
  if ( argc > 3 )
    iDevice = (unsigned int) atoi(argv[3]);
  if ( argc > 4 )
    oDevice = (unsigned int) atoi(argv[4]);
  if ( argc > 5 )
    iOffset = (unsigned int) atoi(argv[5]);
  if ( argc > 6 )
    oOffset = (unsigned int) atoi(argv[6]);

  // Let RtAudio print messages to stderr.
  adac.showWarnings( true );

  // Set the same number of channels for both input and output.
  unsigned int bufferFrames = 512;
  RtAudio::StreamParameters iParams, oParams;
  iParams.nChannels = channels;
  iParams.firstChannel = iOffset;
  oParams.nChannels = channels;
  oParams.firstChannel = oOffset;

  if ( iDevice == 0 )
    iParams.deviceId = adac.getDefaultInputDevice();
  else {
    if ( iDevice >= deviceIds.size() )
      iDevice = getDeviceIndex( adac.getDeviceNames(), true );
    iParams.deviceId = deviceIds[iDevice];
  }
  if ( oDevice == 0 )
    oParams.deviceId = adac.getDefaultOutputDevice();
  else {
    if ( oDevice >= deviceIds.size() )
      oDevice = getDeviceIndex( adac.getDeviceNames() );
    oParams.deviceId = deviceIds[oDevice];
  }
  
  RtAudio::StreamOptions options;
  //options.flags |= RTAUDIO_NONINTERLEAVED;
  struct userData data;
  // data.bufferBytes = bufferFrames * channels * sizeof( MY_TYPE ); avec micro
  data.channels = channels; // avec fichier
  data.positionInFile = 0;
  data.NSamplesInFile = nRead;
  data.samples        = fileSamples.data();

  if ( adac.openStream( &oParams, &iParams, FORMAT, fs, &bufferFrames, &inout, &data, &options ) ) {
    goto cleanup;
  }

  if ( adac.isStreamOpen() == false ) goto cleanup;

  // Test RtAudio functionality for reporting latency.
  std::cout << "\nStream latency = " << adac.getStreamLatency() << " frames" << std::endl;

  if ( adac.startStream() ) goto cleanup;

  char input;
  std::cout << "\nRunning ... press <enter> to quit (buffer frames = " << bufferFrames << ").\n";
  std::cin.get(input);

  // Stop the stream.
  if ( adac.isStreamRunning() )
    adac.stopStream();

 cleanup:
  if ( adac.isStreamOpen() ) adac.closeStream();

  return 0;
}
