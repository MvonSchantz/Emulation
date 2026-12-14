#include "pch.h"
#include "CppUnitTest.h"
#include "WatcomEmulation.h"

#include <windows.h>

#include <direct.h>
#include <stdio.h>
#include <string.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    static const unsigned int ciDefaultDrive = 0;

    static const unsigned int ciMaximumClusterCount = 0xFFFF;

    static const unsigned long long ullGateRequiredFreeBytes = 10ull * 1024ull * 1024ull;

    static unsigned int ReadCurrentDrive(void)
    {
        return static_cast<unsigned int>(_getdrive());
    }

    static void ReadCurrentDriveRootPath(char *strRootPath)
    {
        sprintf(strRootPath, "%c:\\", static_cast<char>('A' + ReadCurrentDrive() - 1));
    }

    struct HostGeometry
    {
        unsigned long long ullSectorsPerCluster;
        unsigned long long ullBytesPerSector;
        unsigned long long ullFreeClusters;
        unsigned long long ullTotalClusters;
    };

    static void ReadHostGeometry(HostGeometry* precGeometry)
    {
        char strRootPath[4];
        DWORD dwSectorsPerCluster;
        DWORD dwBytesPerSector;
        DWORD dwNumberOfFreeClusters;
        DWORD dwTotalNumberOfClusters;

        ReadCurrentDriveRootPath(strRootPath);

        Assert::IsTrue(GetDiskFreeSpaceA(strRootPath, &dwSectorsPerCluster, &dwBytesPerSector,
            &dwNumberOfFreeClusters, &dwTotalNumberOfClusters) != 0);

        precGeometry->ullSectorsPerCluster = dwSectorsPerCluster;
        precGeometry->ullBytesPerSector = dwBytesPerSector;
        precGeometry->ullFreeClusters = dwNumberOfFreeClusters;
        precGeometry->ullTotalClusters = dwTotalNumberOfClusters;
    }

    TEST_CLASS(WatcomDriveFreeSpaceTests)
    {
    public:
        TEST_METHOD(DefaultDriveNumberAnswersTheCountsOfTheCurrentDrive)
        {
            struct _diskfree_t recDefaultDrive;
            struct _diskfree_t recCurrentDrive;
            unsigned int iCurrentDrive = ReadCurrentDrive();

            memset(&recDefaultDrive, 0, sizeof(recDefaultDrive));
            memset(&recCurrentDrive, 0, sizeof(recCurrentDrive));

            Assert::AreEqual(0u, _dos_getdiskfree(ciDefaultDrive, &recDefaultDrive));
            Assert::AreEqual(0u, _dos_getdiskfree(iCurrentDrive, &recCurrentDrive));

            Assert::AreEqual(recCurrentDrive.total_clusters, recDefaultDrive.total_clusters);
            Assert::AreEqual(recCurrentDrive.avail_clusters, recDefaultDrive.avail_clusters);
            Assert::AreEqual(recCurrentDrive.sectors_per_cluster, recDefaultDrive.sectors_per_cluster);
            Assert::AreEqual(recCurrentDrive.bytes_per_sector, recDefaultDrive.bytes_per_sector);
        }

        TEST_METHOD(DefaultDriveNumberAnswersTheGeometryOfAFileSystem)
        {
            struct _diskfree_t recDefaultDrive;
            unsigned int iFreeBytes;

            memset(&recDefaultDrive, 0, sizeof(recDefaultDrive));

            Assert::AreEqual(0u, _dos_getdiskfree(ciDefaultDrive, &recDefaultDrive));

            iFreeBytes = static_cast<unsigned int>(recDefaultDrive.avail_clusters)
                * static_cast<unsigned int>(recDefaultDrive.sectors_per_cluster)
                * static_cast<unsigned int>(recDefaultDrive.bytes_per_sector);

            Assert::IsTrue(recDefaultDrive.bytes_per_sector > 0);
            Assert::IsTrue(recDefaultDrive.sectors_per_cluster > 0);
            Assert::IsTrue(recDefaultDrive.total_clusters > 0);
            Assert::IsTrue(iFreeBytes > 0);
        }

        TEST_METHOD(ClusterCountsAnswerTheHostCountsSaturatedAtTheFieldCeiling)
        {
            struct _diskfree_t recDefaultDrive;
            HostGeometry recHostGeometry;
            unsigned long long ullExpectedFreeClusters = ciMaximumClusterCount;
            unsigned long long ullExpectedTotalClusters = ciMaximumClusterCount;

            memset(&recDefaultDrive, 0, sizeof(recDefaultDrive));
            ReadHostGeometry(&recHostGeometry);

            if (recHostGeometry.ullFreeClusters < ciMaximumClusterCount)
            {
                ullExpectedFreeClusters = recHostGeometry.ullFreeClusters;
            }
            if (recHostGeometry.ullTotalClusters < ciMaximumClusterCount)
            {
                ullExpectedTotalClusters = recHostGeometry.ullTotalClusters;
            }

            Assert::AreEqual(0u, _dos_getdiskfree(ciDefaultDrive, &recDefaultDrive));

            Assert::AreEqual(static_cast<unsigned short>(recHostGeometry.ullSectorsPerCluster),
                recDefaultDrive.sectors_per_cluster);
            Assert::AreEqual(static_cast<unsigned short>(recHostGeometry.ullBytesPerSector),
                recDefaultDrive.bytes_per_sector);
            Assert::AreEqual(static_cast<unsigned short>(ullExpectedFreeClusters),
                recDefaultDrive.avail_clusters);
            Assert::AreEqual(static_cast<unsigned short>(ullExpectedTotalClusters),
                recDefaultDrive.total_clusters);
        }

        TEST_METHOD(FreeBytesAnswerTheHostFreeBytesClampedAtTheGeometryCeiling)
        {
            struct _diskfree_t recDefaultDrive;
            HostGeometry recHostGeometry;
            unsigned long long ullAnsweredFreeBytes;
            unsigned long long ullHostFreeBytes;
            unsigned long long ullExpectedFreeBytes;
            unsigned long long ullGeometryCeiling;

            memset(&recDefaultDrive, 0, sizeof(recDefaultDrive));
            ReadHostGeometry(&recHostGeometry);

            ullHostFreeBytes = recHostGeometry.ullFreeClusters
                * recHostGeometry.ullSectorsPerCluster * recHostGeometry.ullBytesPerSector;
            ullGeometryCeiling = static_cast<unsigned long long>(ciMaximumClusterCount)
                * recHostGeometry.ullSectorsPerCluster * recHostGeometry.ullBytesPerSector;
            ullExpectedFreeBytes = ullGeometryCeiling;

            if (ullHostFreeBytes < ullGeometryCeiling)
            {
                ullExpectedFreeBytes = ullHostFreeBytes;
            }

            Assert::AreEqual(0u, _dos_getdiskfree(ciDefaultDrive, &recDefaultDrive));

            ullAnsweredFreeBytes = static_cast<unsigned long long>(recDefaultDrive.avail_clusters)
                * recDefaultDrive.sectors_per_cluster * recDefaultDrive.bytes_per_sector;

            Assert::AreEqual(ullExpectedFreeBytes, ullAnsweredFreeBytes);
            Assert::IsTrue(ullAnsweredFreeBytes <= ullHostFreeBytes);
        }

        TEST_METHOD(GateOnFreeBytesAnswersTheGateOfTheHostFreeBytes)
        {
            struct _diskfree_t recDefaultDrive;
            HostGeometry recHostGeometry;
            unsigned long long ullAnsweredFreeBytes;
            unsigned long long ullHostFreeBytes;
            unsigned long long ullGeometryCeiling;

            memset(&recDefaultDrive, 0, sizeof(recDefaultDrive));
            ReadHostGeometry(&recHostGeometry);

            ullHostFreeBytes = recHostGeometry.ullFreeClusters
                * recHostGeometry.ullSectorsPerCluster * recHostGeometry.ullBytesPerSector;
            ullGeometryCeiling = static_cast<unsigned long long>(ciMaximumClusterCount)
                * recHostGeometry.ullSectorsPerCluster * recHostGeometry.ullBytesPerSector;

            Assert::AreEqual(0u, _dos_getdiskfree(ciDefaultDrive, &recDefaultDrive));

            ullAnsweredFreeBytes = static_cast<unsigned long long>(recDefaultDrive.avail_clusters)
                * recDefaultDrive.sectors_per_cluster * recDefaultDrive.bytes_per_sector;

            Assert::IsTrue(ullGateRequiredFreeBytes <= ullGeometryCeiling);
            Assert::AreEqual(ullHostFreeBytes >= ullGateRequiredFreeBytes,
                ullAnsweredFreeBytes >= ullGateRequiredFreeBytes);
        }
    };
}
