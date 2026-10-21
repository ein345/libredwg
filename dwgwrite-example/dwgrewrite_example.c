/*****************************************************************************/
/*  dwgrewrite_example.c - read a DWG file and write it out as a new DWG     */
/*                                                                           */
/*  Decodes the input into the Dwg_Data structures and encodes those again   */
/*  into a new file - it is a real read/write round-trip, not a file copy.   */
/*                                                                           */
/*    dwg_read_file()    decode the input                                    */
/*    dwg_write_file()   encode it into a new file                           */
/*    dwg_read_file()    decode the result again, to check it                */
/*                                                                           */
/*  Only R_2 .. R_2000 can be written, so a newer input (R_2004 .. R_2018)   */
/*  is written as R_2000, exactly like programs/dwgrewrite.c does.           */
/*                                                                           */
/*  Build instructions: see README.md in this directory.                     */
/*****************************************************************************/

/* The C headers must come before <dwg.h>: when the file is compiled as C++,
   dwg.h does "#define restrict __restrict" (needed for MSVC), and any system
   header included afterwards would see a broken "__declspec(restrict)".
   Compiled as C (the default for .c files) dwg.h does not define it at all. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <dwg.h>
#include <dwg_api.h>

#define OUT_VERSION R_2000

#define FAIL(...)                                                             \
  do                                                                          \
    {                                                                         \
      fprintf (stderr, "error: ");                                            \
      fprintf (stderr, __VA_ARGS__);                                          \
      fprintf (stderr, "\n");                                                 \
    }                                                                         \
  while (0)

static unsigned int
count_entities (const Dwg_Data *dwg)
{
  BITCODE_BL i;
  unsigned int n = 0;

  for (i = 0; i < dwg->num_objects; i++)
    if (dwg->object[i].supertype == DWG_SUPERTYPE_ENTITY)
      n++;
  return n;
}

int
main (int argc, char **argv)
{
  const char *filename_in = (argc > 1) ? argv[1] : "example_src.dwg";
  const char *filename_out = (argc > 2) ? argv[2] : "example_dst.dwg";
  Dwg_Data dwg;
  Dwg_Version_Type in_version;
  BITCODE_BL in_objects;
  unsigned int in_entities;
  int error;

  /* 1. Decode the input into memory. Even a non-critical error is fine:
     a real-world drawing often has a few unhandled bits. */
  memset (&dwg, 0, sizeof (dwg));
  error = dwg_read_file (filename_in, &dwg);
  if (error >= DWG_ERR_CRITICAL)
    {
      FAIL ("dwg_read_file(%s) failed: 0x%x", filename_in, (unsigned)error);
      dwg_free (&dwg);
      return 1;
    }
  in_version = (Dwg_Version_Type)dwg.header.version;
  in_objects = dwg.num_objects;
  in_entities = count_entities (&dwg);
  printf ("read  %s: %s, %u objects, %u entities\n", filename_in,
          dwg_version_type (in_version), (unsigned)in_objects, in_entities);

  /* 2. We can only encode up to R_2000. A newer input is converted, which
     loses everything R_2000 has no room for - that is what dwgrewrite does
     with "as r2000". */
  if (dwg.header.version > OUT_VERSION)
    {
      printf ("      %s is newer than R_2000, writing as R_2000\n",
              dwg_version_type (in_version));
      dwg.header.version = OUT_VERSION;
    }

  /* 3. Encode it into the new file. dwg_write_file() deliberately refuses to
     overwrite an existing file (it returns DWG_ERR_IOERROR), so drop it. */
  remove (filename_out);
  error = dwg_write_file (filename_out, &dwg);

  dwg_free (&dwg);

  if (error >= DWG_ERR_CRITICAL)
    {
      FAIL ("dwg_write_file(%s) failed: 0x%x", filename_out, (unsigned)error);
      return 1;
    }
  printf ("wrote %s: %s\n", filename_out,
          dwg_version_type (OUT_VERSION));

  /* 4. Read the result back, to prove that it is a readable DWG. */
  memset (&dwg, 0, sizeof (dwg));
  error = dwg_read_file (filename_out, &dwg);
  if (error >= DWG_ERR_CRITICAL)
    {
      FAIL ("reading back %s failed: 0x%x", filename_out, (unsigned)error);
      dwg_free (&dwg);
      return 1;
    }
  printf ("read  %s: %s, %u objects, %u entities\n", filename_out,
          dwg_version_type (dwg.header.version), (unsigned)dwg.num_objects,
          count_entities (&dwg));
  dwg_free (&dwg);

  return 0;
}
