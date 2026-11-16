/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * This file is part of the libvisio project.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#include <iostream>
#include <memory>

#include <cppunit/extensions/HelperMacros.h>

#include <libvisio/libvisio.h>

#include <libxml/parser.h>
#include <libxml/xpath.h>

#include "xmldrawinggenerator.h"

#ifdef BAD_CAST
#undef BAD_CAST
#endif
#define BAD_CAST(a) const_cast<xmlChar*>(reinterpret_cast<const xmlChar*>(a))

namespace librevenge
{

/// Allows using CPPUNIT_ASSERT_EQUAL() on librevenge::RVNGString instances.
std::ostream &operator <<(std::ostream &s, const RVNGString &string)
{
  return s << string.cstr();
}

}

namespace
{

/// Caller must call xmlXPathFreeObject.
xmlXPathObjectPtr getXPathNode(xmlDocPtr doc, const librevenge::RVNGString &xpath)
{
  xmlXPathContextPtr xpathContext = xmlXPathNewContext(doc);
  xmlXPathObjectPtr xpathObject = xmlXPathEvalExpression(BAD_CAST(xpath.cstr()), xpathContext);
  xmlXPathFreeContext(xpathContext);
  return xpathObject;
}

/// Same as the assertXPath(), but don't assert: return the string instead.
librevenge::RVNGString getXPath(xmlDocPtr doc, const librevenge::RVNGString &xpath, const librevenge::RVNGString &attribute)
{
  CPPUNIT_ASSERT(doc);
  std::unique_ptr<xmlXPathObject, void(*)(xmlXPathObjectPtr)> xpathobject{getXPathNode(doc, xpath), xmlXPathFreeObject};
  xmlNodeSetPtr nodeset = xpathobject->nodesetval;

  librevenge::RVNGString message("XPath '");
  message.append(xpath);
  message.append("': number of nodes is incorrect.");
  CPPUNIT_ASSERT_EQUAL_MESSAGE(message.cstr(), 1, xmlXPathNodeSetGetLength(nodeset));
  if (attribute.empty())
    return librevenge::RVNGString();
  xmlNodePtr node = nodeset->nodeTab[0];
  xmlChar *prop = xmlGetProp(node, BAD_CAST(attribute.cstr()));
  librevenge::RVNGString s((const char *)prop);
  xmlFree(prop);
  return s;
}

/**
 * Assert that xpath exists, and xpath returns exactly one node.
 * xpath's attribute's value must equal to the expectedValue value.
 */
void assertXPath(xmlDocPtr doc, const librevenge::RVNGString &xpath, const librevenge::RVNGString &attribute, const librevenge::RVNGString &expectedValue)
{
  librevenge::RVNGString actualValue = getXPath(doc, xpath, attribute);
  librevenge::RVNGString message("Attribute '");
  message.append(attribute);
  message.append("' of '");
  message.append(xpath);
  message.append("': incorrect value.");
  CPPUNIT_ASSERT_EQUAL_MESSAGE(message.cstr(), expectedValue, actualValue);
}

/// Assert that xpath exists, and does not contain the given attribute
void assertXPathNoAttribute(xmlDocPtr doc, const librevenge::RVNGString &xpath, const librevenge::RVNGString &attribute)
{
  xmlXPathObjectPtr xpathobject = getXPathNode(doc, xpath);
  xmlNodeSetPtr nodeset = xpathobject->nodesetval;
  librevenge::RVNGString message1("In <");
  message1.append(doc->name);
  message1.append(">, XPath '");
  message1.append(xpath);
  message1.append("' number of nodes is incorrect");
  CPPUNIT_ASSERT_EQUAL_MESSAGE(message1.cstr(), 1, xmlXPathNodeSetGetLength(nodeset));
  xmlNodePtr node = nodeset->nodeTab[0];
  librevenge::RVNGString message2("In <");
  message2.append(doc->name);
  message2.append(">, XPath '");
  message2.append(xpath);
  message2.append("' unexpected '");
  message2.append(attribute);
  message2.append("' attribute");
  CPPUNIT_ASSERT_EQUAL_MESSAGE(message2.cstr(), static_cast<xmlChar *>(0), xmlGetProp(node, BAD_CAST(attribute.cstr())));
  xmlXPathFreeObject(xpathobject);
}

void assertBmpDataOffset(xmlDocPtr doc, const librevenge::RVNGString &xpath, const unsigned expectedValue)
{
  const librevenge::RVNGBinaryData bitmap(getXPath(doc, xpath, "binary-data"));
  librevenge::RVNGString message("BMP at '");
  message.append(xpath);
  message.append("': wrong data offset.");
  librevenge::RVNGInputStream *const input = bitmap.getDataStream();
  CPPUNIT_ASSERT(input);
  CPPUNIT_ASSERT_EQUAL(0, input->seek(10, librevenge::RVNG_SEEK_SET));
  unsigned long numBytesRead = 0;
  const unsigned char *const bytes = input->read(4, numBytesRead);
  CPPUNIT_ASSERT_EQUAL(4ul, numBytesRead);
  const unsigned actualValue = bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | (bytes[3] << 24);
  CPPUNIT_ASSERT_EQUAL_MESSAGE(message.cstr(), expectedValue, actualValue);
}

/// Same as the assertXPathContent(), but don't assert: return the string instead.
librevenge::RVNGString getXPathContent(xmlDocPtr doc, const librevenge::RVNGString &xpath)
{
  std::unique_ptr<xmlXPathObject, void(*)(xmlXPathObjectPtr)> xpathobject{getXPathNode(doc, xpath), xmlXPathFreeObject};
  switch (xpathobject->type)
  {
  case XPATH_UNDEFINED:
    CPPUNIT_FAIL("Undefined XPath type");
  case XPATH_NODESET:
  {
    xmlNodeSetPtr nodeset = xpathobject->nodesetval;

    librevenge::RVNGString message("XPath '");
    message.append(xpath);
    message.append("': not found.");
    CPPUNIT_ASSERT_MESSAGE(message.cstr(), xmlXPathNodeSetGetLength(nodeset) > 0);

    xmlNodePtr xmlnode = nodeset->nodeTab[0];
    xmlNodePtr xmlchild = xmlnode->children;
    librevenge::RVNGString s;
    while (xmlchild && xmlchild->type != XML_TEXT_NODE)
      xmlchild = xmlchild->next;
    if (xmlchild && xmlchild->type == XML_TEXT_NODE)
      s = (reinterpret_cast<char *>((xmlnode->children[0]).content));
    return s;
  }
  case XPATH_BOOLEAN:
    return xpathobject->boolval ? librevenge::RVNGString("true") : librevenge::RVNGString("false");
  case XPATH_STRING:
    return librevenge::RVNGString(reinterpret_cast<char *>(xpathobject->stringval));
  case XPATH_NUMBER:
#ifdef LIBXML_XPTR_LOCS_ENABLED
  case XPATH_POINT:
  case XPATH_RANGE:
  case XPATH_LOCATIONSET:
#endif
  case XPATH_USERS:
  case XPATH_XSLT_TREE:
    CPPUNIT_FAIL("Unsupported XPath type");
  default:
    CPPUNIT_FAIL("Invalid XPath type");
  }

}
/// Assert that xpath exists, and its content equals to content.
void assertXPathContent(xmlDocPtr doc, const librevenge::RVNGString &xpath, const librevenge::RVNGString &content)
{
  librevenge::RVNGString message("XPath '");
  message.append(xpath);
  message.append("': contents of child does not match.");
  CPPUNIT_ASSERT_EQUAL_MESSAGE(message.cstr(), content, getXPathContent(doc, xpath));
}

/// Paints an XML representation of filename into buffer, then returns the parsed buffer content.
xmlDocPtr parse(const char *filename, xmlBufferPtr buffer)
{
  librevenge::RVNGString path(TDOC "/");
  path.append(filename);
  librevenge::RVNGFileStream input(path.cstr());
  CPPUNIT_ASSERT(libvisio::VisioDocument::isSupported(&input));

  xmlTextWriterPtr writer = xmlNewTextWriterMemory(buffer, 0);
  CPPUNIT_ASSERT(writer);
  CPPUNIT_ASSERT(xmlTextWriterStartDocument(writer, 0, 0, 0) >= 0);
  libvisio::XmlDrawingGenerator painter(writer);

  CPPUNIT_ASSERT(libvisio::VisioDocument::parse(&input, &painter));

  CPPUNIT_ASSERT(xmlTextWriterEndDocument(writer) >= 0);
  xmlFreeTextWriter(writer);

  // std::cerr << "XML is '" << (const char *)xmlBufferContent(buffer) << "'" << std::endl;
  return xmlParseMemory((const char *)xmlBufferContent(buffer), xmlBufferLength(buffer));
}

}

class ImportTest : public CPPUNIT_NS::TestFixture
{
  // disable copying
  ImportTest(const ImportTest &);
  ImportTest &operator=(const ImportTest &);

  CPPUNIT_TEST_SUITE(ImportTest);
  CPPUNIT_TEST(testVsd6Textfields);
  CPPUNIT_TEST(testVsdxMetadataTitle);
  CPPUNIT_TEST(testVsdMetadataTitleMs1252);
  CPPUNIT_TEST(testVsdMetadataTitleUtf8);
  CPPUNIT_TEST(testVsdUserDefinedMetadata);
  CPPUNIT_TEST(testVsdxUserDefinedMetadata);
  CPPUNIT_TEST(testVsdxImportBgColorFromTheme);
#if LIBXML_VERSION >= 20902
  CPPUNIT_TEST(testVsdxCharBgColor);
#endif
  CPPUNIT_TEST(testVsdTextBlockWithoutBgColor);
  CPPUNIT_TEST(testVsdxTextBkgndColorFromStylesheet);
  CPPUNIT_TEST(testVsdNumericFormat);
  CPPUNIT_TEST(testVsdDateTimeFormatting);
  CPPUNIT_TEST(testVsd11FormatLine);
  CPPUNIT_TEST(testVsd11TextfieldsWithAngle);
  CPPUNIT_TEST(testVsd11TextfieldsWithUnits);
  CPPUNIT_TEST(testVsd11DrawingUnitsType);
  CPPUNIT_TEST(testBmpFileHeader);
  CPPUNIT_TEST(testBmpFileHeader2);
  CPPUNIT_TEST(testVsdxImportDefaultFillColour);
  CPPUNIT_TEST(testVsdxQuickStyleFillMatrix);
  CPPUNIT_TEST(testVsdxQuickStyleFillStyle);
  CPPUNIT_TEST(testVsdxFillStylesFromTheme1);
  CPPUNIT_TEST(testVsdxFillStylesFromTheme2);
  CPPUNIT_TEST(testVsdxFillStylesFromTheme3);
  CPPUNIT_TEST(testVsdxFillStylesFromTheme4);
  CPPUNIT_TEST(testVsdxFillStylesFromTheme5);
  CPPUNIT_TEST(testVsdxFillStylesFromTheme6);
  CPPUNIT_TEST(testVsdxGradientFillStops);
  CPPUNIT_TEST(testVsdxCroppedBitmaps);

  CPPUNIT_TEST(testVsdxPageSelfReferenceCycle);
  CPPUNIT_TEST(testVsdxTabRowShortPrefix);
  CPPUNIT_TEST(testVsdChunkLengthAfterNestedStreams);

  CPPUNIT_TEST_SUITE_END();

  void testVsd6Textfields();
  void testVsdxMetadataTitle();
  void testVsdMetadataTitleMs1252();
  void testVsdMetadataTitleUtf8();
  void testVsdUserDefinedMetadata();
  void testVsdxUserDefinedMetadata();
  void testVsdxImportBgColorFromTheme();
  void testVsdxCharBgColor();
  void testVsdTextBlockWithoutBgColor();
  void testVsdxTextBkgndColorFromStylesheet();
  void testVsdNumericFormat();
  void testVsd11FormatLine();
  void testVsdDateTimeFormatting();
  void testVsd11TextfieldsWithAngle();
  void testVsd11TextfieldsWithUnits();
  void testVsd11DrawingUnitsType();
  void testBmpFileHeader();
  void testBmpFileHeader2();

  void testVsdxImportDefaultFillColour();
  void testVsdxQuickStyleFillMatrix();
  void testVsdxQuickStyleFillStyle();

  void testVsdxFillStylesFromTheme1();
  void testVsdxFillStylesFromTheme2();
  void testVsdxFillStylesFromTheme3();
  void testVsdxFillStylesFromTheme4();
  void testVsdxFillStylesFromTheme5();
  void testVsdxFillStylesFromTheme6();
  void testVsdxGradientFillStops();
  void testVsdxCroppedBitmaps();

  void testVsdxPageSelfReferenceCycle();
  void testVsdxTabRowShortPrefix();
  void testVsdChunkLengthAfterNestedStreams();

  xmlBufferPtr m_buffer;
  xmlDocPtr m_doc;

public:
  ImportTest();
  virtual void setUp();
  virtual void tearDown();
};

ImportTest::ImportTest()
  : m_buffer(0),
    m_doc(0)
{
}

void ImportTest::setUp()
{
  CPPUNIT_ASSERT(!m_buffer);
  m_buffer = xmlBufferCreate();
  CPPUNIT_ASSERT(m_buffer);

  CPPUNIT_ASSERT(!m_doc);
}

void ImportTest::tearDown()
{
  xmlFreeDoc(m_doc);
  m_doc = 0;

  xmlBufferFree(m_buffer);
  m_buffer = 0;
}

// tdf#126292
void ImportTest::testVsd6Textfields()
{
  m_doc = parse("Visio6PlanWithDimensions.vsd", m_buffer);
  assertXPathContent(m_doc, "/document/page/layer[2]/textObject/paragraph[2]/span/insertText", "80,00 sq. ft.");
  assertXPath(m_doc, "/document/page/layer[3]/textObject/paragraph/span[1]", "background-color", "#80c864");
  assertXPathContent(m_doc, "/document/page/layer[3]/textObject/paragraph/span[1]/insertText", "Bold Custom Color ");
  assertXPath(m_doc, "/document/page/layer[3]/textObject/paragraph/span[2]", "background-color", "#80c864");
  assertXPathContent(m_doc, "/document/page/layer[3]/textObject/paragraph/span[2]/insertText", "10'-0\" ");
  assertXPath(m_doc, "/document/page/layer[4]/textObject/paragraph/span", "background-color", "#ffffff");
  assertXPathContent(m_doc, "/document/page/layer[4]/textObject/paragraph/span/insertText", "6'-0\"");
  assertXPath(m_doc, "/document/page/layer[7]/textObject/paragraph/span", "background-color", "#ff00ff");
  assertXPathContent(m_doc, "/document/page/layer[7]/textObject/paragraph/span/insertText", "Indexed color 5'-0\"");
  assertXPath(m_doc, "/document/page/layer[8]/textObject/paragraph/span", "background-color", 0);
  assertXPathContent(m_doc, "/document/page/layer[8]/textObject/paragraph/span/insertText", "Without Background color 10'-0\"");
}

void ImportTest::testVsdxMetadataTitle()
{
  m_doc = parse("fdo86664.vsdx", m_buffer);
  // The setDocumentMetaData() call was missing, so the node did not exist.
  assertXPath(m_doc, "/document/setDocumentMetaData", "title", "mytitle");
  assertXPath(m_doc, "/document/setDocumentMetaData", "subject", "mysubject");
  assertXPath(m_doc, "/document/setDocumentMetaData", "initial-creator", "vmiklos creator");
  // Test <dcterms:created> and <dcterms:modified>.
  assertXPath(m_doc, "/document/setDocumentMetaData", "creation-date", "2014-11-24T10:35:17Z");
  assertXPath(m_doc, "/document/setDocumentMetaData", "date", "2014-11-24T10:41:22Z");
  assertXPath(m_doc, "/document/setDocumentMetaData", "keyword", "mytag");
  assertXPath(m_doc, "/document/setDocumentMetaData", "description", "mycomment");
  assertXPath(m_doc, "/document/setDocumentMetaData", "creator", "vmiklos modifier");
  assertXPath(m_doc, "/document/setDocumentMetaData", "category", "mycategory");
}

void ImportTest::testVsdMetadataTitleMs1252()
{
  m_doc = parse("fdo86729-ms1252.vsd", m_buffer);
  // Test windows-1252 -> UTF-8 conversion, provided by ICU.
  assertXPath(m_doc, "/document/setDocumentMetaData", "title", "mytitle\xC3\xA9\xC3\xA1");

  assertXPath(m_doc, "/document/setDocumentMetaData", "subject", "mysubject");
  assertXPath(m_doc, "/document/setDocumentMetaData", "initial-creator", "vmiklos creator");
  // There is only one author/last-modifier field in the file, so make sure creator is the same as initial-creator.
  assertXPath(m_doc, "/document/setDocumentMetaData", "creator", "vmiklos creator");
  assertXPath(m_doc, "/document/setDocumentMetaData", "keyword", "mytag");
  assertXPath(m_doc, "/document/setDocumentMetaData", "description", "mycomment");
}

void ImportTest::testVsdMetadataTitleUtf8()
{
  m_doc = parse("fdo86729-utf8.vsd", m_buffer);
  // Test the case when the string is UTF-8 encoded already in the file.
  assertXPath(m_doc, "/document/setDocumentMetaData", "title", "mytitle\xC3\xA9\xC3\xA1\xC5\x91\xC5\xB1");
  // Test <dcterms:created> and <dcterms:modified>.
  assertXPath(m_doc, "/document/setDocumentMetaData", "creation-date", "2014-11-26T08:24:56Z");
  assertXPath(m_doc, "/document/setDocumentMetaData", "date", "2014-11-26T08:24:56Z");
}

void ImportTest::testVsdUserDefinedMetadata()
{
  m_doc = parse("dwg.vsd", m_buffer);
  assertXPath(m_doc, "/document/setDocumentMetaData", "category", "Category test");
  assertXPath(m_doc, "/document/setDocumentMetaData", "company", "Company test");
  assertXPath(m_doc, "/document/setDocumentMetaData", "template", "BASICD_M.VSTX");
}

void ImportTest::testVsdxUserDefinedMetadata()
{
  m_doc = parse("dwg.vsdx", m_buffer);
  assertXPath(m_doc, "/document/setDocumentMetaData", "category", "Category test");
  assertXPath(m_doc, "/document/setDocumentMetaData", "company", "Company test");
  assertXPath(m_doc, "/document/setDocumentMetaData", "language", "en-US");
  assertXPath(m_doc, "/document/setDocumentMetaData", "template", "BASICD_M.VSTX");
}

void ImportTest::testVsdxImportBgColorFromTheme()
{
  m_doc = parse("color-boxes.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#759fcc");
  assertXPath(m_doc, "/document/page/layer[2]//setStyle[2]", "fill-color", "#70ad47");
  assertXPath(m_doc, "/document/page/layer[3]//setStyle[2]", "fill-color", "#fec000");
  assertXPath(m_doc, "/document/page/layer[4]//setStyle[2]", "fill-color", "#41719c");
  assertXPath(m_doc, "/document/page/layer[5]//setStyle[2]", "fill-color", "#ed7d31");
  assertXPath(m_doc, "/document/page/layer[6]//setStyle[2]", "fill-color", "#bdd0e9");
  assertXPath(m_doc, "/document/page/layer[7]//setStyle[2]", "fill-color", "#5b9bd5");
}

void ImportTest::testVsdxCharBgColor()
{
  m_doc = parse("bgcolor.vsdx", m_buffer);
  assertXPathNoAttribute(m_doc, "/document/page/layer[1]/textObject/paragraph[1]/span", "background-color");
  assertXPathNoAttribute(m_doc, "/document/page/layer[1]/textObject/paragraph[2]/span", "background-color");
  assertXPath(m_doc, "/document/page/layer[2]/textObject/paragraph[1]/span", "background-color", "#9dbb61");
  assertXPath(m_doc, "/document/page/layer[2]/textObject/paragraph[2]/span", "background-color", "#9dbb61");
  assertXPath(m_doc, "/document/page/layer[3]/textObject/paragraph[1]/span", "background-color", "#9dbb61");
  assertXPath(m_doc, "/document/page/layer[3]/textObject/paragraph[2]/span", "background-color", "#9dbb61");
}

void ImportTest::testVsdTextBlockWithoutBgColor()
{
  m_doc = parse("no-bgcolor.vsd", m_buffer);
  assertXPathNoAttribute(m_doc, "/document/page/layer[5]/textObject/paragraph[1]/span", "background-color");
}

void ImportTest::testVsdxTextBkgndColorFromStylesheet()
{
  m_doc = parse("tdf136564-WhiteTextBackground.vsdx", m_buffer);
  assertXPathNoAttribute(m_doc, "/document/page/layer[2]/textObject/paragraph/span", "background-color");
  assertXPathContent(m_doc, "/document/page/layer[2]/textObject/paragraph/span/insertText", "First triangle without background");

  assertXPathNoAttribute(m_doc, "/document/page/layer[3]/textObject/paragraph/span", "background-color");
  assertXPathContent(m_doc, "/document/page/layer[3]/textObject/paragraph/span/insertText", "Second triangle without background");

  // Without the accompanying fix in place, this test would have failed with:
  // equality assertion failed
  // - Expected: #ffffff
  // - Actual  :
  assertXPath(m_doc, "/document/page/layer[4]/textObject/paragraph/span", "background-color", "#ffffff");
  assertXPath(m_doc, "/document/page/layer[4]/textObject/paragraph/span", "color", "#000000");
  assertXPathContent(m_doc, "/document/page/layer[4]/textObject/paragraph/span/insertText", "By default Text is with white Background");
}

void ImportTest::testVsdNumericFormat()
{
  m_doc = parse("tdf76829-numeric-format.vsd", m_buffer);
  assertXPathContent(m_doc, "/document/page[1]/textObject[1]/paragraph[1]/span/insertText", "Number of lines, generic format: 1");
  assertXPathContent(m_doc, "/document/page[1]/textObject[2]/paragraph[1]/span/insertText", "Number of lines, Number decimal places:: 1.00");
  assertXPathContent(m_doc, "/document/page[1]/textObject[4]/paragraph[1]/span/insertText", "Creation date, generic: 07/06/2019");
  assertXPathContent(m_doc, "/document/page[1]/textObject[6]/paragraph[1]/span/insertText", "Creation date, {{dd.MM.yyyy}}/Polish custom format: 07/06/2019");

  //TODO Add support for custom formatting:
  //assertXPathContent(m_doc, "/document/page[1]/textObject[3]/paragraph[1]/span/insertText", "Number of lines, percentage format: 100.00%");
  //assertXPathContent(m_doc, "/document/page[1]/textObject[7]/paragraph[1]/span/insertText", "Creation date, {{dd.MM.yyyy}} German format:: 07.06.2019");
}

void ImportTest::testVsdDateTimeFormatting()
{
  m_doc = parse("tdf76829-datetime-format.vsd", m_buffer);
  assertXPathContent(m_doc, "/document/page/textObject/paragraph/span/insertText", "11/30/2005");
}


// tdf#126402
void ImportTest::testVsd11FormatLine()
{
  m_doc = parse("Visio11FormatLine.vsd", m_buffer);
  assertXPathNoAttribute(m_doc, "/document/page/setStyle[4]", "marker-end-center");

  // Centered filled circle, copied from LO to be able to edit
  assertXPath(m_doc, "/document/page/setStyle[5]", "marker-end-path",
              "m462 1118-102-29-102-51-93-72-72-93-51-102-29-102-13-105 13-102 29-106 51-102 72-89 93-72 102-50 102-34 106-9 101 9 106 34 98 50 93 72 72 89 51 102 29 106 13 102-13 105-29 102-51 102-72 93-93 72-98 51-106 29-101 13z");
  assertXPath(m_doc, "/document/page/setStyle[5]", "marker-end-center", "true");
  // Centered line
  assertXPath(m_doc, "/document/page/setStyle[5]", "marker-start-path", "M1 2l1 -1l20 20l-1 1zM11 11v12h1v-10z");
  assertXPath(m_doc, "/document/page/setStyle[5]", "marker-start-center", "true");

  assertXPath(m_doc, "/document/page/setStyle[6]", "marker-end-path",
              "m1286 0 1200 2789v211h-114l-986-2392v2392h-200v-2392l-1072 2392h-114v-211z");
  assertXPathNoAttribute(m_doc, "/document/page/setStyle[6]", "marker-end-center");
  assertXPath(m_doc, "/document/page/setStyle[6]", "marker-start-center", "true");
  assertXPathNoAttribute(m_doc, "/document/page/setStyle[11]", "marker-start-center");
  assertXPath(m_doc, "/document/page/setStyle[11]", "marker-end-center", "true");
  assertXPathNoAttribute(m_doc, "/document/page/setStyle[12]", "marker-end-center");
  assertXPath(m_doc, "/document/page/setStyle[12]", "marker-start-center", "true");
}

// tdf#126292
void ImportTest::testVsd11TextfieldsWithAngle()
{
  m_doc = parse("Visio11TextFieldsWithAngle.vsd", m_buffer);
  assertXPathContent(m_doc, "/document/page/textObject[1]/paragraph/span/insertText", "TextField GeometryAngleGeneral -30");
  assertXPathContent(m_doc, "/document/page/textObject[2]/paragraph/span/insertText", "TextField GeometryAngleRadians -0.5236 rad");
  assertXPathContent(m_doc, "/document/page/textObject[3]/paragraph/span/insertText", "TextField GeometryAngleDegrees -30 deg");
}

// tdf#126292
void ImportTest::testVsd11TextfieldsWithUnits()
{
  m_doc = parse("Visio11TextFieldsWithUnits.vsd", m_buffer);
  assertXPathContent(m_doc, "/document/page/textObject[2]/paragraph[1]/span/insertText", "Number1 with unit [cm] 1 cm");
  assertXPathContent(m_doc, "/document/page/textObject[3]/paragraph[1]/span/insertText", "Number 1 with unit [cm] hidden 1");
  assertXPathContent(m_doc, "/document/page/textObject[4]/paragraph[1]/span/insertText", "Number 1 without unit 1");
  assertXPathContent(m_doc, "/document/page/textObject[5]/paragraph[1]/span/insertText[2]", "with unit [mm] 1 mm");
  assertXPathContent(m_doc, "/document/page/textObject[6]/paragraph[1]/span/insertText", "Number 1 with [%] unit 1%");
  assertXPathContent(m_doc, "/document/page/textObject[7]/paragraph[1]/span/insertText", "Number -1 without unit -1");
  assertXPathContent(m_doc, "/document/page/textObject[8]/paragraph[1]/span/insertText", "1 Ciceros 1 c");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[9]/paragraph[1]/span/insertText", "1 (31.12.1899) date without unit 31.12.1899");
  assertXPathContent(m_doc, "/document/page/textObject[10]/paragraph[1]/span/insertText", "1 degrees 1 deg");
  assertXPathContent(m_doc, "/document/page/textObject[11]/paragraph[1]/span/insertText", "1 elapsed week 1 ew.");
  //TODO assertXPathContent(m_doc, "/document/page/textObject[12]/paragraph[1]/span/insertText", "1 Acre 1 acres");
  //TODO assertXPathContent(m_doc, "/document/page/textObject[13]/paragraph[1]/span/insertText", "1 sq. Centimeter 1 cm^2");
  //TODO assertXPathContent(m_doc, "/document/page/textObject[14]/paragraph[1]/span/insertText", "1 sq. hectares 1 ha");
  //TODO assertXPathContent(m_doc, "/document/page/textObject[15]/paragraph[1]/span/insertText", "1 sq inches 1 in^2");
  assertXPathContent(m_doc, "/document/page/textObject[16]/paragraph[1]/span/insertText", "Number 100 with [%] unit 100%");
  assertXPathContent(m_doc, "/document/page/textObject[17]/paragraph[1]/span/insertText", "Didots 1 d");
  //TODO Add check with 1000 didots
  assertXPathContent(m_doc, "/document/page/textObject[18]/paragraph[1]/span/insertText", "Points 1 pt");
  assertXPathContent(m_doc, "/document/page/textObject[19]/paragraph[1]/span/insertText", "Picas 1 p");
  assertXPathContent(m_doc, "/document/page/textObject[20]/paragraph[1]/span/insertText", "Inch 1 in");
  assertXPathContent(m_doc, "/document/page/textObject[21]/paragraph[1]/span/insertText", "Feet 1 ft");
  assertXPathContent(m_doc, "/document/page/textObject[22]/paragraph[1]/span/insertText", "1 elapsed day 1 ed.");
  assertXPathContent(m_doc, "/document/page/textObject[23]/paragraph[1]/span/insertText", "1 kilometer 1 km");
  assertXPathContent(m_doc, "/document/page/textObject[24]/paragraph[1]/span/insertText", "1 radians 1 rad");
  assertXPathContent(m_doc, "/document/page/textObject[25]/paragraph[1]/span/insertText", "1 yard 1 yd");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[26]/paragraph[1]/span/insertText", "1 sq Feet 1 ft^2");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[27]/paragraph[1]/span/insertText", "1 kilometers 1 km^2");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[28]/paragraph[1]/span/insertText", "1 miles 1 mi^2");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[29]/paragraph[1]/span/insertText", "1 Inches in fractions 1,5 in");
  assertXPathContent(m_doc, "/document/page/textObject[30]/paragraph[1]/span/insertText", "1 elapsed hours1 eh. ");
  assertXPathContent(m_doc, "/document/page/textObject[31]/paragraph[1]/span/insertText", "1 el. Minutes 1 em.");
  assertXPathContent(m_doc, "/document/page/textObject[32]/paragraph[1]/span/insertText", "1 el. Sec 1 es.");
  assertXPathContent(m_doc, "/document/page/textObject[33]/paragraph[1]/span/insertText", "1 miles 1 mi");
  assertXPathContent(m_doc, "/document/page/textObject[34]/paragraph[1]/span/insertText", "1 nautical miles 1 nm.");
  assertXPathContent(m_doc, "/document/page/textObject[35]/paragraph[1]/span/insertText", "ANGLE 1 seconds 0 deg 0 min 1 sec");
  assertXPathContent(m_doc, "/document/page/textObject[36]/paragraph[1]/span/insertText", "ANGLE seconds 130 deg 49 min 9 sec");
  assertXPathContent(m_doc, "/document/page/textObject[37]/paragraph[1]/span/insertText", "1000 didots 1000 d");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[38]/paragraph[1]/span/insertText", "1 date with unitout unit 31.12.1899");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[39]/paragraph[1]/span/insertText", "1 date with radians unit 31.12.1899");
  // TODO assertXPathContent(m_doc, "/document/page/textObject[40]/paragraph[1]/span/insertText", "1 date with currency unit zł 1,00");
}

void ImportTest::testVsd11DrawingUnitsType()
{
  // Without the accompanying fix in place, this test would have failed with:
  //   Test name: ImportTest::testVsd11DrawingUnitsTypeequality assertion failed
  // - Expected: 180.0 cm x 394.0 cm
  // - Actual  : 70.9 x 394.0 cm
  // - XPath '/document/page/textObject[12]/paragraph/span/insertText': contents of child does not match.
  m_doc = parse("tdf154379-DrawingUnits-type.vsd", m_buffer);
  assertXPathContent(m_doc, "/document/page/textObject[12]/paragraph/span/insertText", "180.0 cm x 394.0 cm");
}

void ImportTest::testBmpFileHeader()
{
  m_doc = parse("bitmaps.vsd", m_buffer);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[1]", 62);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[2]", 62);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[3]", 62);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[4]", 118);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[5]", 118);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[6]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[7]", 1078);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[8]", 1078);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[9]", 1078);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[10]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[11]", 1078);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[12]", 1078);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[13]", 1078);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[14]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[15]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[16]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[17]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[18]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[19]", 54);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[20]", 54);
}

void ImportTest::testBmpFileHeader2()
{
  m_doc = parse("bitmaps2.vsd", m_buffer);
  assertBmpDataOffset(m_doc, "/document/page/drawGraphicObject[1]", 62);
  assertBmpDataOffset(m_doc, "/document/page/layer/drawGraphicObject[1]", 330);
}

void ImportTest::testVsdxImportDefaultFillColour()
{
  // Without the accompanying fix in place, this test would have failed with:
  // equality assertion failed
  // - Expected: #5b9bd5
  // - Actual  : #ffffff
  m_doc = parse("blue-box.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#5b9bd5");
}

void ImportTest::testVsdxQuickStyleFillMatrix()
{
  // Without the accompanying fix in place, this test would have failed with:
  // equality assertion failed
  // - Expected: #ffffff
  // - Actual  : #5b9bd5
  // - Attribute 'fill-color' of '/document/page/layer/layer/setStyle[1]': incorrect value.

  m_doc = parse("tdf154379-QuickStyleFillMatrix.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer/layer/setStyle[1]", "fill", "solid");
  assertXPath(m_doc, "/document/page/layer/layer/setStyle[1]", "fill-color", "#ffffff");
  assertXPath(m_doc, "/document/page/layer/layer/setStyle[1]", "stroke-color", "#5b9bd5");
  assertXPath(m_doc, "/document/page/layer/layer/setStyle[2]", "fill", "none");
  assertXPath(m_doc, "/document/page/layer/layer/setStyle[2]", "fill-color", "#ffffff");
  assertXPath(m_doc, "/document/page/layer/layer/setStyle[2]", "stroke-color", "#5b9bd5");

  assertXPath(m_doc, "/document/page/layer/textObject/paragraph[1]/span", "color", "#5b9bd5");
  assertXPathNoAttribute(m_doc, "/document/page/layer/textObject/paragraph[1]/span", "background-color");
  assertXPathContent(m_doc, "/document/page/layer/textObject/paragraph[1]/span/insertText", " Kommissionierungs");

  assertXPath(m_doc, "/document/page/layer/textObject/paragraph[2]/span", "color", "#5b9bd5");
  assertXPathNoAttribute(m_doc, "/document/page/layer/textObject/paragraph[2]/span", "background-color");
  assertXPathContent(m_doc, "/document/page/layer/textObject/paragraph[2]/span/insertText", "Beleg ");
}

void ImportTest::testVsdxQuickStyleFillStyle()
{
  // Without the accompanying fix in place, this test would have failed with:
  // equality assertion failed
  // - Expected: #ffffff
  // - Actual  : #fec000
  m_doc = parse("qs-box.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#ffffff");
}

void ImportTest::testVsdxFillStylesFromTheme1()
{
  m_doc = parse("testfile1.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#000000");
  assertXPath(m_doc, "/document/page/layer[2]//setStyle[2]", "fill-color", "#45b664");
}

void ImportTest::testVsdxFillStylesFromTheme2()
{
  m_doc = parse("testfile3.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#b43500");
  assertXPath(m_doc, "/document/page/layer[2]//setStyle[2]", "fill-color", "#ffc000");
  assertXPath(m_doc, "/document/page/layer[3]//setStyle[2]", "fill-color", "#000000");
  assertXPath(m_doc, "/document/page/layer[4]//setStyle[2]", "fill-color", "#ffffff");
}

void ImportTest::testVsdxFillStylesFromTheme3()
{
  m_doc = parse("testfile4.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#000000");
  assertXPath(m_doc, "/document/page/layer[2]//setStyle[2]", "fill-color", "#ffffff");
}

void ImportTest::testVsdxFillStylesFromTheme4()
{
  m_doc = parse("testfile5.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#ffffff");
}

void ImportTest::testVsdxFillStylesFromTheme5()
{
  m_doc = parse("office_varient4.vsdx", m_buffer);
  assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#4372c4");
}

void ImportTest::testVsdxFillStylesFromTheme6()
{
  m_doc = parse("testfile6.vsdx", m_buffer);
  // The first shape still has a wrong fill.
  // The expected value would be #4672c4, but we get #bdd0e9 instead.
  //assertXPath(m_doc, "/document/page/layer[1]//setStyle[2]", "fill-color", "#4672c4");
  assertXPath(m_doc, "/document/page/layer[2]//setStyle[2]", "fill-color", "#000000");
  assertXPath(m_doc, "/document/page/layer[3]//setStyle[2]", "fill-color", "#feffff");
}

// Visio 2013 gradient fills, each shape on its layer. Two opaque stops at the ends are the start
// and end colours alone (the outside of a radial gradient is its start); other gradients keep a
// vector in libodfgen's order: its last stop is at the start, a linear gradient's stops reversed.
void ImportTest::testVsdxGradientFillStops()
{
  m_doc = parse("gradient-fills.vsdx", m_buffer);

  // linear, 90 degrees (from the top down), red to blue
  assertXPath(m_doc, "/document/page/layer[1]/setStyle[1]", "fill", "gradient");
  assertXPath(m_doc, "/document/page/layer[1]/setStyle[1]", "style", "linear");
  assertXPath(m_doc, "/document/page/layer[1]/setStyle[1]", "angle", "0.0000");
  assertXPath(m_doc, "/document/page/layer[1]/setStyle[1]", "start-color", "#ff0000");
  assertXPath(m_doc, "/document/page/layer[1]/setStyle[1]", "end-color", "#0000ff");
  xmlXPathObjectPtr vectors = getXPathNode(m_doc, "count(/document/page/layer[1]/setStyle[1]/linearGradient)");
  CPPUNIT_ASSERT_EQUAL(0.0, vectors->floatval);
  xmlXPathFreeObject(vectors);

  // linear, 0 degrees, red, green and blue: blue (the last stop) first
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]", "angle", "90.0000");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]", "start-color", "#ff0000");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]/linearGradient/item[1]", "stop-color", "#0000ff");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]/linearGradient/item[1]", "offset", "0.0000%");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]/linearGradient/item[2]", "stop-color", "#00c000");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]/linearGradient/item[2]", "offset", "50.0000%");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]/linearGradient/item[3]", "stop-color", "#ff0000");
  assertXPath(m_doc, "/document/page/layer[2]/setStyle[1]/linearGradient/item[3]", "offset", "100.0000%");

  // radial from the centre, red to blue: blue outside
  assertXPath(m_doc, "/document/page/layer[3]/setStyle[1]", "style", "radial");
  assertXPath(m_doc, "/document/page/layer[3]/setStyle[1]", "start-color", "#0000ff");
  assertXPath(m_doc, "/document/page/layer[3]/setStyle[1]", "end-color", "#ff0000");
  vectors = getXPathNode(m_doc, "count(/document/page/layer[3]/setStyle[1]/radialGradient)");
  CPPUNIT_ASSERT_EQUAL(0.0, vectors->floatval);
  xmlXPathFreeObject(vectors);

  // linear, 0 degrees, opaque to transparent red: the transparent stop first
  assertXPath(m_doc, "/document/page/layer[4]/setStyle[1]/linearGradient/item[1]", "stop-opacity", "0.0000%");
  assertXPath(m_doc, "/document/page/layer[4]/setStyle[1]/linearGradient/item[2]", "stop-opacity", "100.0000%");
}

// Pictures larger than their shape (a 4 inch grid of 400 pixels, each shape on its layer): the
// frame is the part inside the shape, fo:clip is measured against the bitmap's original size.
void ImportTest::testVsdxCroppedBitmaps()
{
  m_doc = parse("cropped-pictures.vsdx", m_buffer);

  // PNG without a resolution (96 DPI: 4.1667 inches), its second row's middle two cells
  assertXPath(m_doc, "/document/page/layer[1]/drawGraphicObject", "width", "2.0000in");
  assertXPath(m_doc, "/document/page/layer[1]/drawGraphicObject", "height", "1.0000in");
  assertXPath(m_doc, "/document/page/layer[1]/drawGraphicObject", "x", "0.5000in");
  assertXPath(m_doc, "/document/page/layer[1]/setStyle", "clip", "rect(1.0417in, 1.0417in, 2.0833in, 1.0417in)");
  // PNG at 200 DPI (pHYs): 2 inches
  assertXPath(m_doc, "/document/page/layer[2]/setStyle", "clip", "rect(0.5000in, 0.5000in, 1.0000in, 0.5000in)");
  // JPEG at 300 DPI (JFIF density): 1.3333 inches
  assertXPath(m_doc, "/document/page/layer[3]/setStyle", "clip", "rect(0.3333in, 0.3333in, 0.6667in, 0.3333in)");
  // rotated: the frame of the box, rotated with it
  assertXPath(m_doc, "/document/page/layer[4]/drawGraphicObject", "width", "2.0000in");
  assertXPath(m_doc, "/document/page/layer[4]/drawGraphicObject", "rotate", "330.0000");
  assertXPath(m_doc, "/document/page/layer[4]/setStyle", "clip", "rect(1.0417in, 1.0417in, 1.0417in, 1.0417in)");
}

// N="X" on <Position>/<Alignment> is shorter than the "Position"/"Alignment"
// prefix the code skips with +8/+9 - must not read past the xmlChar buffer
void ImportTest::testVsdxTabRowShortPrefix()
{
  librevenge::RVNGString path(TDOC "/tab-short-prefix.vsdx");
  librevenge::RVNGFileStream input(path.cstr());
  CPPUNIT_ASSERT(libvisio::VisioDocument::isSupported(&input));

  xmlTextWriterPtr writer = xmlNewTextWriterMemory(m_buffer, 0);
  CPPUNIT_ASSERT(writer);
  CPPUNIT_ASSERT(xmlTextWriterStartDocument(writer, 0, 0, 0) >= 0);
  libvisio::XmlDrawingGenerator painter(writer);

  (void)libvisio::VisioDocument::parse(&input, &painter);

  CPPUNIT_ASSERT(xmlTextWriterEndDocument(writer) >= 0);
  xmlFreeTextWriter(writer);
}

// pages.xml.rels points at pages.xml - must not recurse forever
void ImportTest::testVsdxPageSelfReferenceCycle()
{
  librevenge::RVNGString path(TDOC "/recursion-cycle.vsdx");
  librevenge::RVNGFileStream input(path.cstr());
  CPPUNIT_ASSERT(libvisio::VisioDocument::isSupported(&input));

  xmlTextWriterPtr writer = xmlNewTextWriterMemory(m_buffer, 0);
  CPPUNIT_ASSERT(writer);
  CPPUNIT_ASSERT(xmlTextWriterStartDocument(writer, 0, 0, 0) >= 0);
  libvisio::XmlDrawingGenerator painter(writer);

  (void)libvisio::VisioDocument::parse(&input, &painter);

  CPPUNIT_ASSERT(xmlTextWriterEndDocument(writer) >= 0);
  xmlFreeTextWriter(writer);
}

// The end of a chunk is its start plus its own length, not the length of the last chunk read in
// its nested streams: the page was empty.
void ImportTest::testVsdChunkLengthAfterNestedStreams()
{
  m_doc = parse("fdo73908.vsd", m_buffer);
  xmlXPathObjectPtr pathCount = getXPathNode(m_doc, "count(/document/page//drawPath)");
  CPPUNIT_ASSERT(pathCount);
  CPPUNIT_ASSERT_EQUAL(25.0, pathCount->floatval);
  xmlXPathFreeObject(pathCount);
  // the page's first and last texts
  xmlXPathObjectPtr firstText = getXPathNode(m_doc, "count(/document/page//insertText[.='Process'])");
  CPPUNIT_ASSERT(firstText);
  CPPUNIT_ASSERT_EQUAL(1.0, firstText->floatval);
  xmlXPathFreeObject(firstText);
  xmlXPathObjectPtr lastText = getXPathNode(m_doc, "count(/document/page//insertText[.='Alicat Remote Panel'])");
  CPPUNIT_ASSERT(lastText);
  CPPUNIT_ASSERT_EQUAL(1.0, lastText->floatval);
  xmlXPathFreeObject(lastText);
}

CPPUNIT_TEST_SUITE_REGISTRATION(ImportTest);

/* vim:set shiftwidth=2 softtabstop=2 expandtab: */
