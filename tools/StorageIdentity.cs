// SPDX-License-Identifier: MIT
// Diagnostic reads only. No move/delete/security/locking APIs.
using System;
using System.ComponentModel;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace MrrStorageReview {
    public sealed class Identity {
        public string volumeSerial, fileId, logicalBytes, allocatedBytes, lastWriteFiletime;
        public uint links, attributes;
        public bool deletePending, directory;
    }
    public static class Native {
        [StructLayout(LayoutKind.Sequential)] struct Time { public uint Low, High; }
        [StructLayout(LayoutKind.Sequential)] struct Info {
            public uint Attrs; public Time Created, Accessed, Written;
            public uint Volume, SizeHigh, SizeLow, Links, IndexHigh, IndexLow;
        }
        [StructLayout(LayoutKind.Sequential)] struct Standard {
            public long Allocation, End;
            public uint Links;
            [MarshalAs(UnmanagedType.U1)] public bool DeletePending;
            [MarshalAs(UnmanagedType.U1)] public bool Directory;
        }
        [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
        static extern SafeFileHandle CreateFileW(string name, uint access, uint share,
            IntPtr security, uint disposition, uint flags, IntPtr template);
        [DllImport("kernel32.dll", SetLastError=true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        static extern bool GetFileInformationByHandle(SafeFileHandle file, out Info info);
        [DllImport("kernel32.dll", SetLastError=true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        static extern bool GetFileInformationByHandleEx(SafeFileHandle file, int kind,
            out Standard info, uint size);
        static string Number(ulong n) { return n.ToString(CultureInfo.InvariantCulture); }
        public static Identity Read(string path) {
            // OPEN_EXISTING, READ_ATTRIBUTES, ordinary read/write/delete sharing.
            // OPEN_REPARSE_POINT and BACKUP_SEMANTICS open directories without traversal.
            using (SafeFileHandle h = CreateFileW(path, 0x80, 7, IntPtr.Zero, 3,
                                                  0x02200000, IntPtr.Zero)) {
                if (h.IsInvalid) throw new Win32Exception(Marshal.GetLastWin32Error(), path);
                Info info; Standard standard;
                if (!GetFileInformationByHandle(h, out info))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), path);
                if (!GetFileInformationByHandleEx(h, 1, out standard,
                                                  (uint)Marshal.SizeOf(typeof(Standard))))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), path);
                if ((info.Attrs & 0x400) != 0) throw new IOException("Reparse point rejected: " + path);
                if (standard.DeletePending) throw new IOException("Pending deletion rejected: " + path);
                if (info.Links != 1) throw new IOException("Hardlink/alias rejected: " + path);
                return new Identity {
                    volumeSerial=Number(info.Volume),
                    fileId=Number(((ulong)info.IndexHigh << 32) | info.IndexLow),
                    logicalBytes=standard.End.ToString(CultureInfo.InvariantCulture),
                    allocatedBytes=standard.Allocation.ToString(CultureInfo.InvariantCulture),
                    lastWriteFiletime=Number(((ulong)info.Written.High << 32) | info.Written.Low),
                    links=info.Links, attributes=info.Attrs,
                    deletePending=standard.DeletePending, directory=standard.Directory
                };
            }
        }
    }
}
