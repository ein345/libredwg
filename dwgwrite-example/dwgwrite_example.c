/*****************************************************************************/
/*  dwgwrite_example.c - create a DWG file from scratch with LibreDWG        */
/*                                                                           */
/*  Shows the LibreDWG "add" API in the usual order:                         */
/*                                                                           */
/*    dwg_new_Document()        a new empty drawing (header, all tables,     */
/*                              model space and paper space)                 */
/*    dwg_add_LAYER()           a new layer                                  */
/*    dwg_model_space_object()  the model space BLOCK_HEADER, which owns     */
/*                              every entity of model space                  */
/*    dwg_add_LINE() ...        the entities                                 */
/*    dwg_add_handleref()       a handle reference, to put the entities on   */
/*                              our layer                                    */
/*    dwg_write_file()          encode everything as DWG                     */
/*    dwg_read_file()           read it back, to prove that it worked        */
/*                                                                           */
/*  Only R_2 .. R_2000 can be written, R_2000 is recommended.                */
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

/* Every entity struct begins with a `parent` pointer to its common
   Dwg_Object_Entity data, which holds layer, colour, linetype, ....
   `aci` is an AutoCAD Color Index: 1 red, 3 green, 5 blue, 256 ByLayer. */
static void
set_entity_common (Dwg_Object_Entity *ent, Dwg_Object_Ref *layer_ref,
                   const int aci)
{
  if (!ent)
    return;
  ent->layer = layer_ref;
  /* dwg_insert_entity() marks some of the entities it adds as nolinks, i.e.
     "derive the prev/next entity links from the object order". AutoCAD then
     opens the file with "Removed 1 unread objects from entity lists" and the
     RECOVER prompt. Writing the explicit prev/next handles instead gives a
     file that opens straight away: AUDIT reports 0 errors. */
  ent->nolinks = 0;
  if (aci > 0)
    ent->color.index = (BITCODE_BS)aci;
}

/* Create `filename` from scratch. Returns 0 on success. */
static int
write_example_dwg (const char *filename)
{
  Dwg_Data *dwg = NULL;
  Dwg_Object *mspace = NULL;
  Dwg_Object_BLOCK_HEADER *blkhdr = NULL;
  Dwg_Object_LAYER *layer = NULL;
  Dwg_Object *layer_obj = NULL;
  Dwg_Object_Ref *layer_ref = NULL;
  Dwg_Entity_LINE *line = NULL;
  Dwg_Entity_CIRCLE *circle = NULL;
  Dwg_Entity_LWPOLYLINE *pline = NULL;
  Dwg_Entity_TEXT *text = NULL;
  dwg_point_3d pt1 = { 0.0, 0.0, 0.0 };
  dwg_point_3d pt2 = { 10.0, 10.0, 0.0 };
  dwg_point_3d center = { 5.0, 5.0, 0.0 };
  dwg_point_3d text_pt = { 0.0, -2.0, 0.0 };
  dwg_point_2d rect[5];
  int error = 0;

  /* 1. A new R_2000 document, metric (imperial=0), no logging. */
  dwg = dwg_new_Document (OUT_VERSION, 0, 0);
  if (!dwg)
    {
      FAIL ("dwg_new_Document() out of memory");
      return 1;
    }

  /* 2. A layer for our entities. */
  layer = dwg_add_LAYER (dwg, "EXAMPLE");
  layer_obj = layer ? dwg_obj_generic_to_object (layer, &error) : NULL;
  if (!layer_obj)
    {
      FAIL ("dwg_add_LAYER() failed");
      dwg_free (dwg);
      free (dwg);
      return 1;
    }
  /* dwg_add_LAYER() leaves the colour at ACI 0, which AutoCAD's AUDIT flags
     as "Color Out of Range" and repairs, so pick a valid ACI (7 = white). */
  layer->color.index = 7;
  /* An absolute reference to that LAYER object, as a hard pointer
     (DWG_HDL_HARDPTR == 5), which is what entities use for their layer. */
  layer_ref = dwg_add_handleref (dwg, DWG_HDL_HARDPTR,
                                 (BITCODE_RLL)layer_obj->handle.value, NULL);

  /* 3. Entities live in a BLOCK_HEADER; model space is the one users draw
     in. */
  mspace = dwg_model_space_object (dwg);
  blkhdr = mspace ? mspace->tio.object->tio.BLOCK_HEADER : NULL;
  if (!blkhdr)
    {
      FAIL ("no model space BLOCK_HEADER");
      dwg_free (dwg);
      free (dwg);
      return 1;
    }

  /* 4. The entities. All of them are UTF-8 in, and copied by the library. */
  line = dwg_add_LINE (blkhdr, &pt1, &pt2);
  circle = dwg_add_CIRCLE (blkhdr, &center, 3.5);

  /* a closed square, counter-clockwise */
  rect[0].x = 0.0;
  rect[0].y = 0.0;
  rect[1].x = 10.0;
  rect[1].y = 0.0;
  rect[2].x = 10.0;
  rect[2].y = 10.0;
  rect[3].x = 0.0;
  rect[3].y = 10.0;
  rect[4].x = 0.0;
  rect[4].y = 0.0;
  pline = dwg_add_LWPOLYLINE (blkhdr, 5, rect);
  if (pline)
    pline->flag = 512; /* 512 == closed */

  text = dwg_add_TEXT (blkhdr, "Hello LibreDWG", &text_pt, 1.0);
  if (text)
    text->width_factor = 1.0; /* dwg_add_TEXT leaves it 0, which AutoCAD
                                 repairs as "width not in range" */

  if (!line || !circle || !pline || !text)
    {
      FAIL ("could not add all entities");
      dwg_free (dwg);
      free (dwg);
      return 1;
    }

  /* 5. Put them on our layer, each in a different colour. */
  set_entity_common (line->parent, layer_ref, 1);   /* red */
  set_entity_common (circle->parent, layer_ref, 3); /* green */
  set_entity_common (pline->parent, layer_ref, 5);  /* blue */
  set_entity_common (text->parent, layer_ref, 0);   /* ByLayer */

  printf ("wrote %s: %s, %u objects, %u objects refs\n", filename,
          dwg_version_type (dwg->header.version), (unsigned)dwg->num_objects,
          (unsigned)dwg->num_object_refs);

  /* 6. Encode it. dwg_write_file() deliberately refuses to overwrite an
     existing file (it returns DWG_ERR_IOERROR), so drop a stale one first. */
  remove (filename);
  error = dwg_write_file (filename, dwg);

  dwg_free (dwg);
  free (dwg);

  if (error >= DWG_ERR_CRITICAL)
    {
      FAIL ("dwg_write_file() failed: 0x%x", (unsigned)error);
      return 1;
    }
  return 0;
}

/* Read the file we just wrote, and report what is in it. */
static int
verify_example_dwg (const char *filename)
{
  Dwg_Data dwg;
  BITCODE_BL i;
  unsigned int num_entities = 0;
  unsigned int num_on_layer = 0;
  int error;

  memset (&dwg, 0, sizeof (dwg));
  error = dwg_read_file (filename, &dwg);
  if (error >= DWG_ERR_CRITICAL)
    {
      FAIL ("dwg_read_file() failed: 0x%x", (unsigned)error);
      dwg_free (&dwg);
      return 1;
    }

  printf ("read back %s: %s, %u objects, %u layers\n", filename,
          dwg_version_type (dwg.header.version), (unsigned)dwg.num_objects,
          (unsigned)dwg_get_layer_count (&dwg));

  /* Walk the object list and pick the entities, as programs/dwg2SVG.c does.
     (The R2000 reader fills neither ownerhandle nor the model space
     block header's entity list, so those cannot be used here.) */
  for (i = 0; i < dwg.num_objects; i++)
    {
      Dwg_Object *obj = &dwg.object[i];
      Dwg_Object_Entity *ent;
      char *layername;
      int lerr = 0;

      if (obj->supertype != DWG_SUPERTYPE_ENTITY)
        continue;
      ent = obj->tio.entity;
      layername = dwg_ent_get_layer_name (ent, &lerr);
      printf ("  entity %-10s layer %-10s color %u\n",
              obj->name ? obj->name : "?", lerr ? "?" : layername,
              (unsigned)ent->color.index);
      num_entities++;
      if (!lerr && layername && strcmp (layername, "EXAMPLE") == 0)
        num_on_layer++;
    }

  dwg_free (&dwg);

  if (num_on_layer != 4)
    {
      FAIL ("expected 4 entities on layer EXAMPLE, got %u", num_on_layer);
      return 1;
    }
  printf ("ok: %u entities, 4 of them on layer EXAMPLE\n", num_entities);
  return 0;
}

int
main (int argc, char **argv)
{
  const char *filename = (argc > 1) ? argv[1] : "example.dwg";

  if (write_example_dwg (filename))
    return 1;
  return verify_example_dwg (filename);
}
