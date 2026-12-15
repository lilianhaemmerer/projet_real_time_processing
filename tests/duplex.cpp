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
  double fs; //freq echant
  // unsigned int bufferBytes; //avec micro
  unsigned int channels; //avec fichier
  MY_TYPE *samples;       // whole audio file in memory
  size_t NSamplesInFile;             // total number of samples in the file
  size_t positionInFile;               // index of the next sample to send
  
  // dump
  double *buff_in;   // dump entrée
  double *buff_out;  // dump sortie
  int tailleBufferDump;        // taille des buffers dump
  int indexIn;        // têtes d'écriture
  int indexOut;

  // autocorrélation
  double *buff_autocorr;
  int tailleBufferAutocorr;
  int indexAutocorr;

  // f0
  double *buff_f0;
  int tailleBufferF0;
  int indexF0;
};


double find_f0_simple(const double* y, int Ny, double fs, double f_min, double f_max) {
    int n_min = static_cast<int>(fs / f_max);
    int n_max = static_cast<int>(fs / f_min);

    if (n_min < 1) n_min = 1;
    if (n_max >= Ny) n_max = Ny - 1;
    if (n_min > n_max) return 0.0;

    int best_n = n_min;
    for (int n = n_min + 1; n <= n_max; ++n) {
        if (y[n] > y[best_n]) {
            best_n = n;
        }
    }

    return fs / static_cast<double>(best_n);
}

int write_buff_dump(double* buff, const int n_buff, double* buff_dump, const int n_buff_dump, int* ind_dump) {

  int i = 0;
  for (i = 0; i < n_buff; i++) 
  {
    if (*ind_dump < n_buff_dump) 
    {
      buff_dump[*ind_dump] = buff[i];
      (*ind_dump)++;
    } else 
    {
      break;
    }
  }

  return i;
}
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
void compute_autocorr(const double* x, const int Nx, double* y, const int Ny) {
  for (int n = 0; n < Ny; n++) {
    double sum = 0.0;
    for (int k = n; k < Nx; k++) {
      sum += x[k] * x[k - n];
    }
    y[n] = sum;
  }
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

int inout( void *outputBuffer, void* inputBuffer, unsigned int nBufferFrames,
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
  MY_TYPE *in = (MY_TYPE *) inputBuffer;

  // size_t N = userdata->bufferBytes / sizeof(MY_TYPE);   // = nBufferFrames * channels avec micro
  size_t N = (size_t) nBufferFrames * userdata->channels; //ave cfichier
  write_buff_dump(in, N, userdata->buff_in, userdata->tailleBufferDump, &userdata->indexIn);

  for (size_t i = 0; i < N; i++) {
      out[i] = userdata->samples[userdata->positionInFile];
      userdata->positionInFile++;
      if (userdata->positionInFile >= userdata->NSamplesInFile)
          userdata->positionInFile = 0;
  }
  write_buff_dump(out, N, userdata->buff_out, userdata->tailleBufferDump, &userdata->indexOut);

  //autocorr
  const int Nx = (int) N;
  const int Ny = Nx; // ou une autre taille <= Nx
  double autocorr_buf[Ny]; // ou std::vector<double> autocorr_buf(Ny)

  compute_autocorr(out, Nx, autocorr_buf, Ny);
  write_buff_dump(autocorr_buf, Ny,
                  userdata->buff_autocorr,
                  userdata->tailleBufferAutocorr,
                  &userdata->indexAutocorr);
  
  // F0
  double f0 = find_f0_simple(autocorr_buf, Ny, userdata->fs, 100.0, 400.0); // a voir en fonction des applications pour le range des la fmax et fmin
  write_buff_dump(&f0, 1, userdata->buff_f0, userdata->tailleBufferF0, &userdata->indexF0);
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
  unsigned int bufferFrames = 512; // 512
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
  data.fs = fs;
  // data.bufferBytes = bufferFrames * channels * sizeof( MY_TYPE ); avec micro
  data.channels = channels; // avec fichier
  data.positionInFile = 0;
  data.NSamplesInFile = nRead;
  data.samples = fileSamples.data();
  data.tailleBufferDump  = fs * 10; //10S
  data.buff_in  = (double*) calloc(data.tailleBufferDump, sizeof(double));
  data.buff_out  = (double*) calloc(data.tailleBufferDump, sizeof(double));
  data.indexIn = data.indexOut = 0;
  // autocirr
  data.tailleBufferAutocorr = data.tailleBufferDump * 2;
  data.buff_autocorr = (double*) calloc(data.tailleBufferAutocorr, sizeof(double));
  data.indexAutocorr = 0;
  // f0
  data.tailleBufferF0 = data.tailleBufferDump; // largement assez (1 valeur par callback)
  data.buff_f0 = (double*) calloc(data.tailleBufferF0, sizeof(double));
  data.indexF0 = 0;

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

// question9
  FILE *f = fopen("/home/lilian/Documents/sicom3A/real_time_processing/BE_tstr_2026_v1(1)/BE_tstr_2026_v1/python/dump_in.bin", "wb");
  fwrite(data.buff_in, sizeof(double), data.indexIn, f);
  fclose(f);

  f = fopen("/home/lilian/Documents/sicom3A/real_time_processing/BE_tstr_2026_v1(1)/BE_tstr_2026_v1/python/dump_out.bin", "wb");
  fwrite(data.buff_out, sizeof(double), data.indexOut, f);
  fclose(f);

  free(data.buff_in);
  free(data.buff_out);

  //autocorr
  f = fopen("/home/lilian/Documents/sicom3A/real_time_processing/BE_tstr_2026_v1(1)/BE_tstr_2026_v1/python/dump_autocorr.bin", "wb");
  if (f != NULL) {
    fwrite(data.buff_autocorr, sizeof(double), data.indexAutocorr, f);
    fclose(f);
  } else {
    perror("fopen dump_autocorr.bin");
  }
  free(data.buff_autocorr);

  // f0
  f = fopen("/home/lilian/Documents/sicom3A/real_time_processing/BE_tstr_2026_v1(1)/BE_tstr_2026_v1/python/dump_f0.bin", "wb");
  if (f != NULL) {
    fwrite(data.buff_f0, sizeof(double), data.indexF0, f);
    fclose(f);
  } else {
    perror("fopen dump_f0.bin");
  }

  free(data.buff_f0);

  return 0;
}
