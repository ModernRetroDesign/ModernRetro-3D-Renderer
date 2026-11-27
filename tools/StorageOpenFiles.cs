// SPDX-License-Identifier: MIT
// Restart Manager DIAGNOSTICS ONLY: no shutdown/restart/cancel/filter APIs.
// Windows maintains temporary session bookkeeping; project resources are not written.
using System;
using System.ComponentModel;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

namespace MrrStorageDesktop {
    public sealed class ResourceUser {
        public uint processId, applicationType, applicationStatus, sessionId;
        public string processStartFiletime, applicationName, serviceName;
    }
    public sealed class ResourceQuery {
        public string status, operation, error;
        public uint errorCode, endSessionErrorCode, rebootReasons;
        public ResourceUser[] users = new ResourceUser[0];
        public bool completeHandleEnumeration = false;
    }
    public static class OpenFiles {
        [StructLayout(LayoutKind.Sequential)] public struct FileTime { public uint Low, High; }
        [StructLayout(LayoutKind.Sequential)] public struct UniqueProcess {
            public uint ProcessId; public FileTime Started;
        }
        [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] public struct ProcessInfo {
            public UniqueProcess Process;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst=256)] public string ApplicationName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst=64)] public string ServiceName;
            public uint ApplicationType, ApplicationStatus, SessionId;
            [MarshalAs(UnmanagedType.Bool)] public bool Restartable;
        }
        [DllImport("rstrtmgr.dll", CharSet=CharSet.Unicode)]
        static extern uint RmStartSession(out uint handle, uint flags, StringBuilder key);
        [DllImport("rstrtmgr.dll", CharSet=CharSet.Unicode)]
        static extern uint RmRegisterResources(uint handle, uint files,
            [In, MarshalAs(UnmanagedType.LPArray, ArraySubType=UnmanagedType.LPWStr)] string[] names,
            uint applications, IntPtr applicationList, uint services, IntPtr serviceNames);
        [DllImport("rstrtmgr.dll", CharSet=CharSet.Unicode)]
        static extern uint RmGetList(uint handle, out uint needed, ref uint count,
            [In, Out] ProcessInfo[] list, out uint rebootReasons);
        [DllImport("rstrtmgr.dll")] static extern uint RmEndSession(uint handle);
        static ResourceQuery Failed(ResourceQuery result, string operation, uint code) {
            result.status="UNAVAILABLE"; result.operation=operation;
            result.errorCode=code; result.error=new Win32Exception((int)code).Message;
            return result;
        }
        public static bool CheckLayout() {
            return Marshal.SizeOf(typeof(UniqueProcess)) == 12 &&
                   Marshal.SizeOf(typeof(ProcessInfo)) == 668;
        }
        public static ResourceQuery Query(string[] files) {
            if (!CheckLayout()) throw new InvalidOperationException("Restart Manager ABI layout differs");
            if (files == null || files.Length == 0) throw new ArgumentException("Exact files required");
            ResourceQuery result=new ResourceQuery();
            uint handle; uint error=RmStartSession(out handle, 0, new StringBuilder(33));
            if (error != 0) return Failed(result,"RmStartSession",error);
            try {
                // One bounded related-file group, not one registry operation per file.
                error=RmRegisterResources(handle,(uint)files.Length,files,0,IntPtr.Zero,0,IntPtr.Zero);
                if (error != 0) return Failed(result,"RmRegisterResources",error);
                uint needed, count=0, reasons;
                error=RmGetList(handle,out needed,ref count,null,out reasons);
                ProcessInfo[] list=null;
                if (error == 234) {
                    // One documented sizing call followed by one allocated-buffer call.
                    // Changed lists/bounds/errors are inconclusive; no denial retries.
                    if (needed == 0 || needed > 4096) {
                        result.status="INCONCLUSIVE_PROCESS_LIST_SIZE"; return result;
                    }
                    list=new ProcessInfo[needed]; count=needed;
                    error=RmGetList(handle,out needed,ref count,list,out reasons);
                }
                if (error != 0) return Failed(result,"RmGetList",error);
                if (count > 0 && (list == null || count > list.Length)) {
                    result.status="INCONCLUSIVE_CHANGED_LIST"; return result;
                }
                result.rebootReasons=reasons;
                result.users=new ResourceUser[count];
                for (int i=0;i<count;i++) {
                    ProcessInfo item=list[i];
                    result.users[i]=new ResourceUser {
                        processId=item.Process.ProcessId,
                        processStartFiletime=(((ulong)item.Process.Started.High << 32) |
                            item.Process.Started.Low).ToString(CultureInfo.InvariantCulture),
                        applicationName=item.ApplicationName, serviceName=item.ServiceName,
                        applicationType=item.ApplicationType, applicationStatus=item.ApplicationStatus,
                        sessionId=item.SessionId
                    };
                }
                result.status=count == 0 ? "NO_REGISTERED_RESOURCE_USERS_REPORTED" : "RESOURCE_USERS_OBSERVED";
                result.operation="RmGetList";
                return result;
            } finally {
                result.endSessionErrorCode=RmEndSession(handle);
                if (result.endSessionErrorCode != 0 && result.status != "UNAVAILABLE")
                    result.status="INCONCLUSIVE_SESSION_END_ERROR";
            }
        }
    }
}
